// FillPhaseDiagram.c (BP3)

/*  This file is a part of Bol Processor
    This project was initiated by Bernard Bel in 1981 and further implemented
    with the help of Jim Kippen, Srikumar K. Subramanian and Anthony Kozar.
    Copyright (c) 1981-2026 by Bernard Bel and contributors
    
    Redistribution and use in source and binary forms, with or without
    modification, are permitted provided that the following conditions are met: 
    
       Redistributions of source code must retain the above copyright notice, 
       this list of conditions and the following disclaimer. 
    
       Redistributions in binary form must reproduce the above copyright notice,
       this list of conditions and the following disclaimer in the documentation
       and/or other materials provided with the distribution. 
    
       Neither the names of the Bol Processor authors nor the names of project
       contributors may be used to endorse or promote products derived from this
       software without specific prior written permission. 
    
    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
    AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
    IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
    ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
    LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
    CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
    SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
    INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
    CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
    ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
    POSSIBILITY OF SUCH DAMAGE.
*/


#ifndef _H_BP3 
#include "-BP3.h"
#endif

#include "-BP3decl.h"

int show_diagram = 0;
int trace_diagram = 0;
int trace_toofast = 0;
int trace_overstrike = 0;
int trace_FindParameterIndex = 0;
int trace_make_silent = 0;
int trace_done_special = 0;
int trace_parameters = 0;

// 2026-11-08: Variations of MIDI parameters (pitchbend, volume, modulation, pressure, panoramic) on each channel.
// A level has a single storage per parameter in 'p_contparameters', so that a value on another channel replaced
// the current variation, e.g. in "_chan(4) _pitchbend(+200) _pitchcont do4_____ _chan(2) _pitchbend(-150) sol4__
// _pitchbend(150) _chan(4) do4______ do4______ _pitchbend(-200)" the second do4 did not continue the variation
// that started on the first do4. The variation of the channel that loses the storage is saved here, it keeps
// counting beats in IncrementParameter(), and it is restored at the next object or value on its channel - fixed by Claude
static ContParameterSpecs **p_SavedChanParam = NULL, **p_SavedChanParamDeft = NULL;
static char **p_SavedChanValid = NULL, **p_SavedChanValidDeft = NULL;
static int SavedChanLevels = 0;
// The table waiting in 'h_table' for an object on the channel (see SetObjectParams()) is saved with the variation.
// 'h_table' has a single entry per parameter, independent of the level, so these are saved per channel only.
static Table **p_SavedChanTable = NULL;
#define SAVEDTABLEINDEX(chan,i) (((long)(chan)) * (IPANORAMIC + 1) + (i))
#define SAVEDCHANINDEX(level,chan,i) ((((long)(level)) * (MAXCHAN + 1) + (chan)) * (IPANORAMIC + 1) + (i))

int AllocateSavedChannelParameters(void) {
	Size n;
	long i;
	SavedChanLevels = Maxlevel + 1;
	n = (Size) SavedChanLevels * (MAXCHAN + 1) * (IPANORAMIC + 1);
	if((p_SavedChanParam = (ContParameterSpecs**) GiveSpace(n * sizeof(ContParameterSpecs))) == NULL) return(ABORT);
	if((p_SavedChanParamDeft = (ContParameterSpecs**) GiveSpace(n * sizeof(ContParameterSpecs))) == NULL) return(ABORT);
	if((p_SavedChanValid = (char**) GiveSpace(n * sizeof(char))) == NULL) return(ABORT);
	if((p_SavedChanValidDeft = (char**) GiveSpace(n * sizeof(char))) == NULL) return(ABORT);
	for(i = 0; i < (long) n; i++) (*p_SavedChanValid)[i] = (*p_SavedChanValidDeft)[i] = FALSE;
	n = (Size) (MAXCHAN + 1) * (IPANORAMIC + 1);
	if((p_SavedChanTable = (Table**) GiveSpace(n * sizeof(Table))) == NULL) return(ABORT);
	for(i = 0; i < (long) n; i++) {
		(*p_SavedChanTable)[i].point = NULL;
		(*p_SavedChanTable)[i].imax = ZERO;
		(*p_SavedChanTable)[i].offset = 0;
		}
	return(OK);
	}

// Called by SetObjectParams() for each object: a saved table waits for an object counted among all channels
void DecrementSavedTableOffsets(int i) {
	int chan;
	Table *t;
	if(p_SavedChanTable == NULL || i < 0 || i > IPANORAMIC) return;
	for(chan = 1; chan <= MAXCHAN; chan++) {
		t = &((*p_SavedChanTable)[SAVEDTABLEINDEX(chan,i)]);
		if(t->point != NULL && t->offset > 0) (t->offset)--;
		}
	}

void DisposeSavedChannelParameters(void) {
	long i,n;
	Coordinates **ptr;
	if(p_SavedChanTable != NULL) {
		n = (long) (MAXCHAN + 1) * (IPANORAMIC + 1);
		for(i = 0; i < n; i++) {
			ptr = (*p_SavedChanTable)[i].point;
			if(ptr != NULL) MyDisposeHandle((Handle*)&ptr);
			}
		MyDisposeHandle((Handle*)&p_SavedChanTable);
		}
	MyDisposeHandle((Handle*)&p_SavedChanParam);
	MyDisposeHandle((Handle*)&p_SavedChanParamDeft);
	MyDisposeHandle((Handle*)&p_SavedChanValid);
	MyDisposeHandle((Handle*)&p_SavedChanValidDeft);
	SavedChanLevels = 0;
	}

// Gives the storage of MIDI parameter 'i' at 'level' to channel 'chan' (1..MAXCHAN): the variation of the channel
// holding it is saved, and the saved variation of 'chan', if any, is restored.
// 'forvalue' is TRUE before a value of 'chan' is written: then the variation of the other channel is always saved.
// Before an object, the switch only occurs if 'chan' has a saved variation: otherwise the object shares the current
// variation, as in "_volumecont _volume(0) C4 {B3 A3, _chan(2) D4 E4} F4 _volume(127)" (-da.checkContControl).
void SwitchParameterChannel(ContParameters **p_contparameters,int level,int i,int chan,Table **h_table,int forvalue) {
	ContParameterSpecs **values;
	int slotchan;
	long is;
	Table *t;
	Coordinates **ptr;

	if(p_SavedChanValid == NULL || level < 0 || level >= SavedChanLevels) return;
	if(i < 0 || i > IPANORAMIC || chan < 1 || chan > MAXCHAN) return;
	values = (*p_contparameters)[level].values;
	if(values == NULL || i >= (*p_contparameters)[level].number) return;
	slotchan = (*values)[i].channel;
	if(slotchan == chan) {
		if(forvalue) (*p_SavedChanValid)[SAVEDCHANINDEX(level,chan,i)] = FALSE;	// A new value replaces it
		return;
		}
	if(slotchan < 1 || slotchan > MAXCHAN) return;
	if(!(*values)[i].known) return;
	if(!forvalue && !(*p_SavedChanValid)[SAVEDCHANINDEX(level,chan,i)]) return;
	is = SAVEDCHANINDEX(level,slotchan,i);
	(*p_SavedChanParam)[is] = (*values)[i];
	(*p_SavedChanParam)[is].point = NULL;
	(*p_SavedChanValid)[is] = TRUE;
	if(h_table != NULL && p_SavedChanTable != NULL) {
		// The table waiting for an object of 'slotchan' is saved, and the one of 'chan', if any, is restored
		t = &((*p_SavedChanTable)[SAVEDTABLEINDEX(slotchan,i)]);
		if(t->point != NULL) {
			ptr = t->point;
			MyDisposeHandle((Handle*)&ptr);
			}
		*t = (*h_table)[i];
		(*h_table)[i].point = NULL;
		(*h_table)[i].imax = ZERO;
		(*h_table)[i].offset = 0;
		t = &((*p_SavedChanTable)[SAVEDTABLEINDEX(chan,i)]);
		if(t->point != NULL) {
			(*h_table)[i] = *t;
			t->point = NULL;
			t->imax = ZERO;
			t->offset = 0;
			}
		}
	is = SAVEDCHANINDEX(level,chan,i);
	if((*p_SavedChanValid)[is]) {
		(*values)[i] = (*p_SavedChanParam)[is];
		(*p_SavedChanValid)[is] = FALSE;
		if(trace_parameters) BPPrintMessage(1,odInfo,"SwitchParameterChannel() level %d param %d: channel %d saved, channel %d restored, ibeats = %.2f maxbeats = %.2f\n",level,i,slotchan,chan,(*values)[i].ibeats,(*values)[i].maxbeats);
		}
	}

void SwitchAllParametersChannel(ContParameters **p_contparameters,int level,int chan,Table **h_table) {
	int i;
	for(i = 0; i <= IPANORAMIC; i++) SwitchParameterChannel(p_contparameters,level,i,chan,h_table,FALSE);
	}

// Copies the saved variations of level 'la' (or its default copy) to level 'lb' (or its default copy)
void CopySavedChannelParameters(int la,int fromdeft,int lb,int todeft) {
	int chan,i;
	long ia,ib;
	if(p_SavedChanValid == NULL || la < 0 || la >= SavedChanLevels || lb < 0 || lb >= SavedChanLevels) return;
	for(chan = 0; chan <= MAXCHAN; chan++) {
		for(i = 0; i <= IPANORAMIC; i++) {
			ia = SAVEDCHANINDEX(la,chan,i); ib = SAVEDCHANINDEX(lb,chan,i);
			if(todeft) {
				(*p_SavedChanParamDeft)[ib] = fromdeft ? (*p_SavedChanParamDeft)[ia] : (*p_SavedChanParam)[ia];
				(*p_SavedChanValidDeft)[ib] = fromdeft ? (*p_SavedChanValidDeft)[ia] : (*p_SavedChanValid)[ia];
				}
			else {
				(*p_SavedChanParam)[ib] = fromdeft ? (*p_SavedChanParamDeft)[ia] : (*p_SavedChanParam)[ia];
				(*p_SavedChanValid)[ib] = fromdeft ? (*p_SavedChanValidDeft)[ia] : (*p_SavedChanValid)[ia];
				}
			}
		}
	}

// int new_thing = 1; // This change should be confirmed (BB 2022-02-17)

int FillPhaseDiagram(tokenbyte ***pp_buff,long* p_numberobjects,unsigned long *p_maxseq,
	int* p_nmax,unsigned long **p_imaxseq,
	double maxseqapprox,int *p_bigitem) {
	unsigned long id,iseq,ip,ip_next,iplot,**p_maxcol,classofinext,tstart,imax;
	unsigned int currswitchstate[MAXCHAN+1]; // 2026-01-03
	float maxbeats,ibeatsvel,maxbeatsvel,**p_deftmaxbeatsvel,ibeatsarticul,maxbeatsarticul,
		**p_deftibeatsarticul,**p_deftmaxbeatsarticul,**p_deftibeatsvel,
		**p_deftibeatsmap,**p_deftmaxbeatsmap,ibeatsmap,maxbeatsmap,
		value,orgval,newval,endvel,endarticul,endval,
		starttranspose,transposeincrement,endtranspose,ibeatstranspose,maxbeatstranspose,
		**p_deftmaxbeatstranspose,**p_deftibeatstranspose,**p_deftstarttranspose,**p_defttransposeincrement;
	double objectduration,**p_im,**p_origin,scale,inext,
		tempo,tempomax,max_tempo_in_skipped_object,prodtempo,speed,s,numberzeros,
		**p_currobject,**p_objectsfound,objectsfound,part_of_ip;
	short rndvel,velcontrol,**p_deftrndvel,**p_deftvelcontrol,**p_deftstartvel,
		velincrement,**p_deftvelincrement,**p_deftarticulincrement,**p_deftstartarticul;
	int i,j,nseq,oldnseq,nseqmem,newswitch,v,ch,gotnewline,foundobject,paramindex,
		failed,paramnameindex,paramvalueindex,maxparam,newxpandval,newkeyval,
		**p_deftxpandval,**p_deftxpandkey,number_skipped,suggested_quantization,
		r,rest,oldm,oldp,**p_seq,**p_deftnseq,startvel,articulincrement,
		startarticul,istop,result,level,nseqplot,instrument,part,channel,a,b;
	long k,kobj;
	Handle h;
	char  line[MAXLIN],overstrike,toofast,skipzeros,foundendconcatenation,just_done,add_zeros,
		iscontinuous,isMIDIcontinuous,tie,old_toofast;
	tokenbyte m,p;
	Table **h_table;
	CurrentParameters currentparameters,**p_deftcurrentparameters;
	ContParameters **p_contparameters,**p_deftcontparameters;
	KeyNumberMap startmap,mapendvalue,mapincrement,**p_deftmapincrement,**p_deftstartmap;
	p_list ****p_waitlist,****p_scriptlist,**tag,**ptag;


	if(CheckEmergency() != OK) return(ABORT);
	if((result=stop(1,"FillPhaseDiagram")) != OK) return(result);
	if(trace_diagram) BPPrintMessage(1,odInfo,"Started filling phase diagram\n");

	AllSolTimeSet = StackFlag = (*p_bigitem) = ToldSkipped = FALSE;

	tstart = ZERO;
	// if(IsMidiDriverOn()) tstart = GetDriverTime(); Fixed by BB 2021-03-27

	just_done = add_zeros = FALSE;
	number_skipped = 0;
	max_tempo_in_skipped_object = 0.;
	old_toofast = FALSE;
	maxseqapprox = ((ceil(maxseqapprox) / Kpress) + 6.) * 1.01;	// This is an approximation.
	if(ShowMessages || MaxObjects > 500L) {
		if(Kpress > 1.) {
			// ShowWindow(Window[wTimeAccuracy]);
			if(Kpress < (double) ULONG_MAX)
				BPPrintMessage(0,odInfo,"Creating phase diagram with compression rate = %u\n",
					(unsigned long)Kpress);
			else
				BPPrintMessage(0,odInfo,"Creating phase diagram with compression rate = %.0f\n",
					Kpress);
			}
		else
			BPPrintMessage(0,odInfo,"Creating phase diagram. (No compression)\n");
	//	BPPrintMessage(0,odInfo,Message);
		}

	if(p_NumberConstant == NULL) maxparam = 0;
	else maxparam = (MyGetHandleSize((Handle)p_NumberConstant) / sizeof(double));

	if((h_table = (Table**) GiveSpace((Size)MAXSTRINGCONSTANTS*sizeof(Table))) == NULL)
		return(ABORT);
	DisposeSavedChannelParameters();
	if(AllocateSavedChannelParameters() != OK) return(ABORT);
	for(i=0; i < MAXSTRINGCONSTANTS; i++) {
		(*h_table)[i].point = NULL;
		(*h_table)[i].imax = ZERO;
		(*h_table)[i].offset = 0;
		}

	if((p_T = (Milliseconds**) GiveSpace((Size) (maxseqapprox+1.)*sizeof(Milliseconds))) == NULL)
		return(ABORT);
	if((p_im = (double**) GiveSpace((Size)Maxconc*sizeof(double))) == NULL)
		return(ABORT);
	if((p_maxcol = (unsigned long**) GiveSpace((Size)Maxconc*sizeof(unsigned long))) == NULL)
		return(ABORT);
	if((p_waitlist = (p_list****) GiveSpace((Size)Maxconc*sizeof(p_list**))) == NULL)
		return(ABORT);
	if((p_scriptlist = (p_list****) GiveSpace((Size)Maxconc*sizeof(p_list**))) == NULL)
		return(ABORT);	
	if((p_origin = (double**) GiveSpace((Size)Maxlevel*sizeof(double))) == NULL)
		return(ABORT);
	if((p_objectsfound = (double**) GiveSpace((Size)Maxlevel*sizeof(double))) == NULL)
		return(ABORT);
	if((p_seq = (int**) GiveSpace((Size)Maxlevel*sizeof(int))) == NULL)
		return(ABORT);
	if((p_deftnseq = (int**) GiveSpace((Size)Maxlevel*sizeof(int))) == NULL)
		return(ABORT);
	if((p_currobject = (double**) GiveSpace((Size)Maxlevel*sizeof(double))) == NULL)
		return(ABORT);
	if((p_deftcurrentparameters = (CurrentParameters**)
				GiveSpace((Size)Maxlevel*sizeof(CurrentParameters))) == NULL)
		return(ABORT);

	if((p_deftvelincrement = (short**) GiveSpace((Size)Maxlevel*sizeof(short))) == NULL)
		return(ABORT);
	if((p_deftstartvel = (short**) GiveSpace((Size)Maxlevel*sizeof(short))) == NULL)
		return(ABORT);
	if((p_deftrndvel = (short**) GiveSpace((Size)Maxlevel*sizeof(short))) == NULL)
		return(ABORT);
	if((p_deftvelcontrol = (short**) GiveSpace((Size)Maxlevel*sizeof(short))) == NULL)
		return(ABORT);
	if((p_deftibeatsvel = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
	if((p_deftmaxbeatsvel = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
		
	if((p_deftarticulincrement = (short**) GiveSpace((Size)Maxlevel*sizeof(short))) == NULL)
		return(ABORT);
	if((p_deftstartarticul = (short**) GiveSpace((Size)Maxlevel*sizeof(short))) == NULL)
		return(ABORT);
	if((p_deftibeatsarticul = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
	if((p_deftmaxbeatsarticul = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);

	if((p_deftmapincrement = (KeyNumberMap**) GiveSpace((Size)Maxlevel*sizeof(KeyNumberMap))) == NULL)
		return(ABORT);
	if((p_deftstartmap = (KeyNumberMap**) GiveSpace((Size)Maxlevel*sizeof(KeyNumberMap))) == NULL)
		return(ABORT);
	if((p_deftibeatsmap = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
	if((p_deftmaxbeatsmap = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
		
	if((p_defttransposeincrement = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
	if((p_deftstarttranspose = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
	if((p_deftibeatstranspose = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
	if((p_deftmaxbeatstranspose = (float**) GiveSpace((Size)Maxlevel*sizeof(float))) == NULL)
		return(ABORT);
		
	if((p_deftxpandval = (int**) GiveSpace((Size)Maxlevel*sizeof(int))) == NULL)
		return(ABORT);
	if((p_deftxpandkey = (int**) GiveSpace((Size)Maxlevel*sizeof(int))) == NULL)
		return(ABORT);
		
	if((p_deftcontparameters = (ContParameters**) GiveSpace((Size)Maxlevel*sizeof(ContParameters))) == NULL)
		return(ABORT);
	if((p_contparameters = (ContParameters**) GiveSpace((Size)Maxlevel*sizeof(ContParameters))) == NULL)
		return(ABORT);

	for(i = 0; i < Maxlevel; i++) {
		(*p_contparameters)[i].values = NULL;
		(*p_contparameters)[i].number = 0;
		(*p_deftcontparameters)[i].values = NULL;
		(*p_deftcontparameters)[i].number = 0;
		
		// Create minimum storage
		FindParameterIndexAndCreateStorage(p_contparameters,i,-1);
		FindParameterIndexAndCreateStorage(p_deftcontparameters,i,-1);
		}

	(*p_nmax) = 0;
	if(trace_toofast) BPPrintMessage(1,odError,"\nMinconc = %ld, Maxconc = %ld, maxseqapprox = %ld\n",(long)Minconc,(long)Maxconc,(long)maxseqapprox);
	// for(nseq=0; nseq <= Minconc; nseq++) {
	for(nseq=0; nseq < Maxconc; nseq++) { // Replaced Minconc with Maxconc by BB 2021-02-26 
		if(MakeNewLineInPhaseTable(nseq,p_nmax,p_im,maxseqapprox,p_maxcol) != OK) {
			BPPrintMessage(0,odError,"=> Unexpectedly, cannot fill phase diagram\n");
			return(ABORT);
			}
		}

	for(nseq=0; nseq < Maxconc; nseq++) {
		(*p_waitlist)[nseq] = (*p_scriptlist)[nseq] = NULL;
		}
	(*p_deftnseq)[0] = nseq = 0;

	if(trace_diagram)
		BPPrintMessage(1,odInfo,"MaxObjects = %d\n",MaxObjects);

	for(k=0; k < MaxObjects; k++) {
		(*p_Instance)[k].object = 0;
		(*p_ObjectSpecs)[k] = NULL;
		(*p_Instance)[k].channel = 0;
		(*p_Instance)[k].scale = DefaultScaleParam;
		(*p_Instance)[k].blockkey = DefaultBlockKey;
		(*p_Instance)[k].transposition = 0;
		(*p_Instance)[k].xpandkey = -1;
		(*p_Instance)[k].xpandval = 0;
		(*p_Instance)[k].randomtime = 0;
		(*p_Instance)[k].seed = NOSEED;
		(*p_Instance)[k].transposefirst = TRUE;
		(*p_Instance)[k].ncycles = 0;
		(*p_Instance)[k].alpha = (*p_Instance)[k].beta = 0.;
		(*p_Instance)[k].velocity = DeftVelocity;
		(*p_Instance)[k].instrument = (*p_Instance)[k].part = (*p_Instance)[k].nseq = 0;
		(*p_Articul)[k] = 0;
		(*p_Instance)[k].capture = -1;
		}

	failed = TRUE;
	result = ABORT;
	if(DisplayTimeSet && !ScriptExecOn && !Improvize) {
	/*	if((AllSolTimeSet=Answer("Display all canonic solutions",'Y')) == ABORT) {
			goto ENDDIAGRAM;
			} */
		StackFlag = AllSolTimeSet || DisplayTimeSet;
		}
	if(!StepTimeSet) {
	// LimTimeSet = TRUE;
	/*	if(!WriteMIDIfile && !Improvize && !OutCsound) {
			my_sprintf(Message,
			"Current time limit is: %4.2f sec. Stop at limit",
				(double) TimeMax/1000.);
			if((LimTimeSet = Answer(Message,'N')) == ABORT)
				goto ENDDIAGRAM;
			} */
		}


	//  -------------  Fill phase diagram ------------------

		
		// kobj = 0		empty object or prolongational gap "_"
		// kobj = 1		silence "-"
		// kobj > 1		non-empty time-object


	tempomax = Prod / Kpress;
	scale = 1.;
	speed = 1.;
	toofast = foundobject = FALSE;
	if(scale != 0.) {
		tempo = speed / scale;
		prodtempo = (Prod / tempo);
		}
	else {
		tempo = prodtempo = 0.;
		toofast = TRUE;
		}
	kobj = (*p_Instance)[1].object = 1;
	oldp = -1; overstrike = FALSE;


	(*p_currobject)[0] = (*p_objectsfound)[0] = 0.;
	(*p_seq)[0] = level = 0;


	for(i = 0; i <= MAXCHAN; i++) {
		PitchbendRange[i] = DeftPitchbendRange;
		VolumeControl[i] = VolumeController;
		PressRate[i] = PitchbendRate[i] = ModulationRate[i] = VolumeRate[i] = PanoramicRate[i]
			= SamplingRate;
		PanoramicControl[i] = PanoramicController;
		}
		
	startarticul = (*p_deftstartarticul)[0] = currentparameters.currarticul = 0;
	startvel = (*p_deftstartvel)[0] = currentparameters.currvel = DeftVelocity;

	velcontrol = (*p_deftvelcontrol)[0] = currentparameters.velcontrol = -1;

	rndvel = (*p_deftrndvel)[0] = currentparameters.rndvel = 0;

	startmap.p1 = startmap.q1 = 0;
	startmap.p2 = startmap.q2 = 127;

	currentparameters.currchan = 1;
	currentparameters.capture = -1;
	currentparameters.scale = DefaultScaleParam;
	currentparameters.blockkey = DefaultBlockKey;
	currentparameters.currinstr = 0;
	currentparameters.currpart = 0;
	currentparameters.chanset = currentparameters.insset = FALSE; // 2026-11-12 - fixed by Claude
	currentparameters.inslevel = 0;
	StartRememberedParameters(); // 2026-11-12 - fixed by Claude

	currentparameters.currtranspose = starttranspose = (*p_deftstarttranspose)[0] = 0.;
	currentparameters.transposefirst = TRUE;
	currentparameters.transposemode = FIXMAPMODE;

	currentparameters.articulmode = currentparameters.velmode = FIXMAPMODE;
	currentparameters.mapmode = OFF;

	currentparameters.xpandkey = (*p_deftxpandkey)[0]  = -1;
	currentparameters.xpandval = (*p_deftxpandval)[0]  = 0;
	orgval = 1.;

	currentparameters.randomtime = 0;
	currentparameters.seed = NOSEED;

	(*p_deftcurrentparameters)[0] = currentparameters;

	velincrement = (*p_deftvelincrement)[0]
		= articulincrement = (*p_deftarticulincrement)[0] = 0;

	transposeincrement = (*p_defttransposeincrement)[0] = 0.;

	maxbeatsvel = (*p_deftmaxbeatsvel)[0]
		= maxbeatsarticul = (*p_deftmaxbeatsarticul)[0]
		= maxbeatsmap = (*p_deftmaxbeatsmap)[0]
		= maxbeatstranspose = (*p_deftmaxbeatstranspose)[0]
		= 1L;
		
	mapincrement.p1 = (*p_deftmapincrement)[0].p1
	= mapincrement.q1 = (*p_deftmapincrement)[0].q1
	= mapincrement.p2 = (*p_deftmapincrement)[0].p2
	= mapincrement.q2 = (*p_deftmapincrement)[0].q2 = 0;

	(*p_origin)[level] = (*p_im)[level];

	foundendconcatenation = skipzeros = FALSE;

	ibeatsvel = ibeatsarticul = ibeatsmap = ibeatstranspose = 0.;

	for(i=0; i <= MAXCHAN; i++) currswitchstate[i] = 0;
	newswitch = TRUE;	// This will reset all switches in the beginning of the item

	nseqplot = Minconc + 1;
	iplot = ZERO;

	instrument = part = 0;
	// 2026-11-12: 'channel' (used for ties) starts at 1 like currentparameters.currchan, so that a note without _chan()
	// and a note after _chan(1) have the same channel. Otherwise "C4& _chan(1) &C4" was a missed tie,
	// and "Missed tied note" displayed channel + 1 after _chan() - fixed by Claude
	channel = 1;
	part_of_ip = Kpress;

	/* for(id=ZERO; ;id += 2) {
		m = (tokenbyte) (**pp_buff)[id];
		p = (tokenbyte) (**pp_buff)[id+1];
		BPPrintMessage(0,odInfo,"id = %d, m = %d, p = %d\n",id,m,p);
		if(m == TEND && p == TEND) break;
		} */
	for(id = istop = ZERO; ;id += 2,istop++) {
	/*	if(istop == 20) istop = 0;
		if((istop == 0 && Button()) && (r=InterruptTimeSet(FALSE,&tstart)) != OK) {
			result = r;
			goto ENDDIAGRAM;
			} */
		m = (tokenbyte) (**pp_buff)[id];
		p = (tokenbyte) (**pp_buff)[id+1];
		if(m == TEND && p == TEND) break;
		if((result=stop(0,"FillPhaseDiagram")) != OK) return(result);
		if(trace_diagram)
			BPPrintMessage(1,odInfo,"\n@@@ FillPhaseDiagram() m = %d p = %d level = %ld nseq = %ld id = %ld\n",m,p,(long)level,(long)nseq,(long)id);
		if(nseq >= 0 && nseq < Maxconc) SetRememberClock((*p_im)[nseq]); // 2026-11-12 - fixed by Claude
		if((m != T3 && m != T47) || p != 0) part_of_ip = Kpress; // Added by BB 2021-03-25

		if(m == T33 || m == T34) {	// _step() or _cont()
			paramnameindex = p;
			if(trace_diagram || trace_toofast) 
				BPPrintMessage(1,odInfo, "_step() or _cont() m = %d paramnameindex = %d paramindex = %d\n",m,paramnameindex,paramindex);
			instrument = ParamNameIndexToInstrument[paramnameindex];
			paramindex = FindParameterIndexAndCreateStorage(p_contparameters,level,paramnameindex);
			if(paramindex >= 0) {
			//	BPPrintMessage(0,odInfo,"#&## paramnameindex = %d, instrument = %d, kobj = %d\n",paramnameindex,instrument,kobj);
				if(instrument >= 0) {
					currentparameters.currinstr = instrument;
					currentparameters.inslevel = level;
					}
			//	(*p_Instance)[kobj].instrument = instrument;
				SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
				UpdateParameter(paramindex,p_contparameters,level,ZERO);
				if(m == T33) (*((*p_contparameters)[level].values))[paramindex].mode = STEPWISE;
				else (*((*p_contparameters)[level].values))[paramindex].mode = CONTINUOUS;
				if(SetVariation(-1,p_deftcurrentparameters,&currentparameters,p_contparameters,level,paramindex,id,*pp_buff,speed,scale,&endval,&mapendvalue,&maxbeats,h_table) != OK)
					goto ENDDIAGRAM;
				if(trace_toofast) BPPrintMessage(1,odInfo,"SetVariation(1) maxbeats = %d endval = %ld\n",maxbeats,(long)endval);
				}
			goto NEXTTOKEN;
			}
		if(m == T36) {	// _fixed()
			paramnameindex = p;
			instrument = ParamNameIndexToInstrument[paramnameindex];
			paramindex = FindParameterIndexAndCreateStorage(p_contparameters,level,paramnameindex);
			if(paramindex >= 0) {
			//	BPPrintMessage(0,odInfo,"#&## paramnameindex = %d, instrument = %d, kobj = %d\n",paramnameindex,instrument,kobj);
				if(instrument >= 0) {
					currentparameters.currinstr = instrument;
					currentparameters.inslevel = level;
					}
				SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
				UpdateParameter(paramindex,p_contparameters,level,ZERO);
				(*((*p_contparameters)[level].values))[paramindex].ibeats = 0.;
				(*((*p_contparameters)[level].values))[paramindex].maxbeats = 1.;
				(*((*p_contparameters)[level].values))[paramindex].increment = 0;
				(*((*p_contparameters)[level].values))[paramindex].mode = FIXMAPMODE;
				(*((*p_contparameters)[level].values))[paramindex].point = NULL;
				}
			goto NEXTTOKEN;
			}
		if(m == T12) {
			switch(p) {
				case 0: // _velcont
				case 1: // _velstep
					startvel = startvel + (velincrement * ibeatsvel / maxbeatsvel);
					currentparameters.currvel = startvel;
					if(p == 0) currentparameters.velmode = STEPWISE;
					else currentparameters.velmode = CONTINUOUS;	// not implemented
					if(SetVariation(T11,p_deftcurrentparameters,&currentparameters,
					p_contparameters,level,-1,id,*pp_buff,speed,scale,&endvel,&mapendvalue,&maxbeatsvel,h_table) != OK)goto ENDDIAGRAM;
					ibeatsvel = 0.;
					if(maxbeatsvel == 0.) {
						maxbeatsvel = 1.; velincrement = 0;
						}
					else velincrement = endvel - startvel;
					break;
				case 2:	// _modstep
				case 3: // _modcont
					paramindex = IMODULATION;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					if(p == 2) (*((*p_contparameters)[level].values))[paramindex].mode = STEPWISE;
					else (*((*p_contparameters)[level].values))[paramindex].mode = CONTINUOUS;
					if(SetVariation(-1,p_deftcurrentparameters,&currentparameters,p_contparameters,level,paramindex,id,
							*pp_buff,speed,scale,&endval,&mapendvalue,&maxbeats,h_table) != OK)
						goto ENDDIAGRAM;
					break;
				case 4:	// _pitchstep
				case 5:	// _pitchcont
					paramindex = IPITCHBEND;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					if(p == 4) {
						(*((*p_contparameters)[level].values))[paramindex].mode = STEPWISE;
						if(trace_toofast) BPPrintMessage(1,odInfo,"_pitchstep level = %d  paramindex = %ld\n",level,(long)paramindex);
						}
					else {
						(*((*p_contparameters)[level].values))[paramindex].mode = CONTINUOUS;
						if(trace_toofast) BPPrintMessage(1,odInfo,"_pitchcont level = %d  paramindex = %ld\n",level,(long)paramindex);
						}
					if(SetVariation(-1,p_deftcurrentparameters,&currentparameters,p_contparameters,level,paramindex,id,
							*pp_buff,speed,scale,&endval,&mapendvalue,&maxbeats,h_table) != OK)
						goto ENDDIAGRAM;
					if(trace_toofast) BPPrintMessage(1,odInfo,"-> pitchbend maxbeats = %d, endval = %ld v0 = %ld v1 = %ld\n",(int)maxbeats,(long)endval,(long)(*((*p_contparameters)[level].values))[paramindex].v0,(long)(*((*p_contparameters)[level].values))[paramindex].v1);
					break;
				case 6:	// _presstep
				case 7:	// _presscont
					paramindex = IPRESSURE;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					if(p == 6) (*((*p_contparameters)[level].values))[paramindex].mode = STEPWISE;
					else (*((*p_contparameters)[level].values))[paramindex].mode = CONTINUOUS;
					if(SetVariation(-1,p_deftcurrentparameters,&currentparameters,p_contparameters,level,paramindex,id,
						*pp_buff,speed,scale,&endval,&mapendvalue,&maxbeats,h_table) != OK)
							goto ENDDIAGRAM;
					break;
				case 8: // _volumestep
				case 9: // _volumecont
					paramindex = IVOLUME;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					if(p == 8) (*((*p_contparameters)[level].values))[paramindex].mode = STEPWISE;
					else (*((*p_contparameters)[level].values))[paramindex].mode = CONTINUOUS;
					if(SetVariation(-1,p_deftcurrentparameters,&currentparameters,p_contparameters,level,paramindex,id,
						*pp_buff,speed,scale,&endval,&mapendvalue,&maxbeats,h_table) != OK)
							goto ENDDIAGRAM;
					break;
				case 10: // _articulstep
				case 11: // _articulcont
					startarticul = startarticul + (articulincrement * ibeatsarticul / maxbeatsarticul);
					currentparameters.currarticul = startarticul;
					if(p == 10) currentparameters.articulmode = STEPWISE;
					else currentparameters.articulmode = CONTINUOUS;	// not implemented
					if(SetVariation(T20,p_deftcurrentparameters,&currentparameters,p_contparameters,level,-1,id,
							*pp_buff,speed,scale,&endarticul,&mapendvalue,&maxbeatsarticul,h_table) != OK)
						goto ENDDIAGRAM;
					
					ibeatsarticul = 0;
					if(maxbeatsarticul == 0) {
						maxbeatsarticul = 1; articulincrement = 0;
						}
					else articulincrement = endarticul - startarticul;
					
					break;
				case 12: // _velfixed
					currentparameters.velmode = FIXMAPMODE;
					startvel = startvel + (velincrement * ibeatsvel / maxbeatsvel);
					currentparameters.currvel = startvel;
					ibeatsvel = 0.; maxbeatsvel = 1.; velincrement = 0.;
					break;
				case 13: // _modfixed
					paramindex = IMODULATION;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					(*((*p_contparameters)[level].values))[paramindex].ibeats = 0.;
					(*((*p_contparameters)[level].values))[paramindex].maxbeats = 1.;
					(*((*p_contparameters)[level].values))[paramindex].increment = 0;
					(*((*p_contparameters)[level].values))[paramindex].mode = FIXMAPMODE;
					(*((*p_contparameters)[level].values))[paramindex].point = NULL;
					(*((*p_contparameters)[level].values))[paramindex].active = FALSE;
					break;
				case 14: // _pitchfixed
					paramindex = IPITCHBEND;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					(*((*p_contparameters)[level].values))[paramindex].ibeats = 0.;
					(*((*p_contparameters)[level].values))[paramindex].maxbeats = 1.;
					(*((*p_contparameters)[level].values))[paramindex].increment = 0;
					(*((*p_contparameters)[level].values))[paramindex].mode = FIXMAPMODE;
					(*((*p_contparameters)[level].values))[paramindex].point = NULL;
					(*((*p_contparameters)[level].values))[paramindex].active = FALSE; // 2026-11-03
					break;
				case 15: // _pressfixed
					paramindex = IPRESSURE;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					(*((*p_contparameters)[level].values))[paramindex].ibeats = 0.;
					(*((*p_contparameters)[level].values))[paramindex].maxbeats = 1.;
					(*((*p_contparameters)[level].values))[paramindex].increment = 0;
					(*((*p_contparameters)[level].values))[paramindex].mode = FIXMAPMODE;
					(*((*p_contparameters)[level].values))[paramindex].point = NULL;
					(*((*p_contparameters)[level].values))[paramindex].active = FALSE;
					break;
				case 16: // _volumefixed
					paramindex = IVOLUME;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					(*((*p_contparameters)[level].values))[paramindex].ibeats = 0.;
					(*((*p_contparameters)[level].values))[paramindex].maxbeats = 1.;
					(*((*p_contparameters)[level].values))[paramindex].increment = 0;
					(*((*p_contparameters)[level].values))[paramindex].mode = FIXMAPMODE;
					(*((*p_contparameters)[level].values))[paramindex].point = NULL;
					(*((*p_contparameters)[level].values))[paramindex].active = FALSE;
					break;
				case 17: // _articulfixed
					currentparameters.articulmode = FIXMAPMODE;
					startarticul = startarticul + (articulincrement * ibeatsarticul / maxbeatsarticul);
					currentparameters.currarticul = startarticul;
					ibeatsarticul = 0; maxbeatsarticul = 1; articulincrement = 0;
					break;
				case 18: // _panfixed
					paramindex = IPANORAMIC;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					(*((*p_contparameters)[level].values))[paramindex].ibeats = 0.;
					(*((*p_contparameters)[level].values))[paramindex].maxbeats = 1.;
					(*((*p_contparameters)[level].values))[paramindex].increment = 0;
					(*((*p_contparameters)[level].values))[paramindex].mode = FIXMAPMODE;
					(*((*p_contparameters)[level].values))[paramindex].point = NULL;
					(*((*p_contparameters)[level].values))[paramindex].active = FALSE;
					break;
				case 19: // _panstep
				case 20: // _pancont
					paramindex = IPANORAMIC;
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					UpdateParameter(paramindex,p_contparameters,level,ZERO);
					if(p == 19) (*((*p_contparameters)[level].values))[paramindex].mode = STEPWISE;
					else (*((*p_contparameters)[level].values))[paramindex].mode = CONTINUOUS;
					if(SetVariation(-1,p_deftcurrentparameters,&currentparameters,p_contparameters,level,paramindex,id,
							*pp_buff,speed,scale,&endval,&mapendvalue,&maxbeats,h_table) != OK)
						goto ENDDIAGRAM;
					break;
				case 25: // _mapfixed
					currentparameters.mapmode = FIXMAPMODE;
					startmap.p1 = startmap.p1 + (mapincrement.p1 * ibeatsmap / maxbeatsmap);
					startmap.q1 = startmap.q1 + (mapincrement.q1 * ibeatsmap / maxbeatsmap);
					startmap.p2 = startmap.p2 + (mapincrement.p2 * ibeatsmap / maxbeatsmap);
					startmap.q2 = startmap.q2 + (mapincrement.q2 * ibeatsmap / maxbeatsmap);
					currentparameters.map0 = startmap;
					mapincrement.p1 = mapincrement.q1 = mapincrement.p2 = mapincrement.q2 = 0;
					ibeatsmap = 0; maxbeatsmap = 1;
					if(startmap.p1 == startmap.q1 && startmap.p2 == startmap.q2) {
						startmap.p1 = startmap.q1 = 0;
						startmap.p2 = startmap.q2 = 127;
						currentparameters.mapmode = OFF;
						}
					break;
				case 23: // _randomize
					currentparameters.seed = RANDOMIZE;
					break;
				case 26: // _mapcont
				case 27: // _mapstep
					startmap.p1 = startmap.p1 + (mapincrement.p1 * ibeatsmap / maxbeatsmap);
					startmap.q1 = startmap.q1 + (mapincrement.q1 * ibeatsmap / maxbeatsmap);
					startmap.p2 = startmap.p2 + (mapincrement.p2 * ibeatsmap / maxbeatsmap);
					startmap.q2 = startmap.q2 + (mapincrement.q2 * ibeatsmap / maxbeatsmap);
					currentparameters.map0 = startmap;
					ibeatsmap = 0.; maxbeatsmap = 1.;
					mapincrement.p1 = mapincrement.q1 = mapincrement.p2 = mapincrement.q2 = 0;
					if(p == 27) currentparameters.mapmode = STEPWISE;
					else currentparameters.mapmode = CONTINUOUS;
					if(SetVariation(T37,p_deftcurrentparameters,&currentparameters,p_contparameters,level,-1,id,
							*pp_buff,speed,scale,&endval,&mapendvalue,&maxbeatsmap,h_table) != OK)
						goto ENDDIAGRAM;
					
					ibeatsmap = 0.;
					if(maxbeatsmap == 0.) {
						maxbeatsmap = 1.;
						mapincrement.p1 = mapincrement.q1 = mapincrement.p2 = mapincrement.q2 = 0;
						}
					else {
						mapincrement.p1 = mapendvalue.p1 - startmap.p1;
						mapincrement.q1 = mapendvalue.q1 - startmap.q1;
						mapincrement.p2 = mapendvalue.p2 - startmap.p2;
						mapincrement.q2 = mapendvalue.q2 - startmap.q2;
						}
					break;
				case 28: // _transposefixed
					currentparameters.transposemode = FIXMAPMODE;
					starttranspose = starttranspose + (transposeincrement * ibeatstranspose / maxbeatstranspose);
					currentparameters.currtranspose = starttranspose;
					ibeatstranspose = 0.; maxbeatstranspose = 1.; transposeincrement = 0.;
					break;
				case 29: // _transposecont
				case 30: // _transposestep
					starttranspose = starttranspose + (transposeincrement * ibeatstranspose / maxbeatstranspose);
					currentparameters.currtranspose = starttranspose;
					if(p == 30) currentparameters.transposemode = STEPWISE;
					else currentparameters.transposemode = CONTINUOUS;	// not implemented
					if(SetVariation(T26,p_deftcurrentparameters,&currentparameters,p_contparameters,level,-1,id,
							*pp_buff,speed,scale,&endtranspose,&mapendvalue,
							&maxbeatstranspose,h_table) != OK)
						goto ENDDIAGRAM;
					ibeatstranspose = 0.;
					if(maxbeatstranspose == 0.) {
						maxbeatstranspose = 1.; transposeincrement = 0;
						}
					else transposeincrement = endtranspose - starttranspose;
					break;
				}
			goto NEXTTOKEN;
			}
		if(((m == T3 || m == T47) && p < Jbol) || m == T4 || m == T25 || (m == T9 && p < Jpatt)) {
			// Sound-object or simple note or silence or time pattern
			if(trace_diagram || trace_toofast) {
				BPPrintMessage(1,odInfo,"\n••• m = %ld p = %ld id = %ld",(long)m,(long)p,(long)id);
				if(m == T3 && p > 1) BPPrintMessage(1,odInfo," (*p_MIDIsize)[p] = %ld (*p_CsoundSize)[p] = %ld\n",(*p_MIDIsize)[p],(*p_CsoundSize)[p]);
				else BPPrintMessage(1,odInfo,"\n");
				}
			toofast = (tempo > tempomax || tempo == 0.);
			just_done = FALSE;
			if(p >= 1) add_zeros = TRUE; // 2025-01-16
		//	if(!new_thing || (m != T3 && m != T47) || p != 0 || !toofast || skipzeros || ((m == T3 || m == T47) && p == 0 && toofast && part_of_ip >= Kpress)) { 
			if((m != T3 && m != T47) || p != 0 || !toofast || skipzeros || ((m == T3 || m == T47) && p == 0 && toofast && part_of_ip >= Kpress)) { 
				((*p_im)[nseq]) += Kpress;
				ip = Class((*p_im)[nseq]);
				just_done = TRUE;
				}
			if(ip > maxseqapprox) {
				BPPrintMessage(1,odError,"\n=> Error nseq = %ld Class((*p_im)[nseq]) = %ld maxseqapprox = %ld\n",
					(long)nseq,ip,(long)maxseqapprox);
				goto ENDDIAGRAM;
				}
			overstrike = FALSE;
			nseqmem = nseq;
			tie = FALSE;
			if(m == T25) {
				tie = (*(p_Tie_note[channel]))[p]; 
				if(trace_diagram || trace_toofast)
					BPPrintMessage(1,odInfo,"Tie_note? m = %d p = %d channel = %d tie =  %d\n",m,p,channel,tie);
				}
			else if(instrument >= 0 && instrument < MAXINSTRUMENTS && (m == T3 || m == T47)) {
				tie = (*(p_Tie_event[instrument]))[p]; 
				}
			else tie = FALSE;
			if(trace_diagram) BPPrintMessage(1,odInfo,"Tie_event m = %d, p = %d, tie = %d, foundendconcatenation = %d\n",m,p,tie,(int) foundendconcatenation);
			if(foundendconcatenation && tie) {
				if(trace_diagram || trace_toofast)
					BPPrintMessage(1,odInfo,"With foundendconcatenation <%d|%d> last object = %d\n",m,p,(int)kobj);
				// 2026-11-13: p_Tie_note and p_Tie_event count the open ties of each key, instead of being TRUE or FALSE.
				// With a flag, two parallel ties of the same key on the same channel, e.g. cello and double bass playing "E2& ... &E2"
				// on channel 16, set it once: the second "&E2" was taken for an orphan end tie and skipped, so the preceding object
				// of its line was prolonged over its time slot (oboe F4 in m.25 of -da.Prelude-to-a-Tragedy) - fixed by Claude
				if(m == T25) (*(p_Tie_note[channel]))[p]--;
				else if(instrument >= 0 && (m == T3 || m == T47)) (*(p_Tie_event[instrument]))[p]--;
				if(Plot(INTIME,&nseqplot,&iplot,&overstrike,FALSE,p_nmax,p_maxcol,p_im,p_Seq,
					&nseq,maxseqapprox,ip,1) != OK) goto ENDDIAGRAM;
				oldm = m; oldp = p;
				(*p_maxcol)[nseq] = ip;
				}
			else {
				objectduration = 0.;
				if(tie && (m == T25 || m == T9 || ((m == T3 || m == T47) && p > 0))) { 
					//	BPPrintMessage(1,odInfo,"\nCase 1 tie = %d\n",tie);
					if(trace_diagram || trace_toofast) BPPrintMessage(1,odInfo,"GetSymbolicDuration() with tie, nseq = %ld level = %ld m = %ld p = %ld speed = %.2f scale = %.2f prodtempo = %.2f id = %ld kobj = %d\n",(long)nseq,(long)level,(long)m,(long)p,speed,scale,prodtempo,id,(int)kobj);
					objectduration = GetSymbolicDuration(NO,*pp_buff,m,p,id,speed,scale,channel,instrument,part,foundendconcatenation,level);
					if(trace_diagram || trace_toofast) BPPrintMessage(1,odInfo,"=> End GetSymbolicDuration() objectduration = %.2f id = %ld, %ld|%ld\n",objectduration,(long)id,(long)m,(long)p);
					}
				iscontinuous = isMIDIcontinuous = FALSE;
				if(p > 0) {
					oldm = m; oldp = p;
					skipzeros = FALSE;
					// 2026-11-08: the object uses the MIDI parameters of its channel - fixed by Claude
					SwitchAllParametersChannel(p_contparameters,level,currentparameters.currchan,h_table);
					if((*p_contparameters)[level].number > 0) {
						for(i = 0; i < (*p_contparameters)[level].number; i++) {
							if(trace_toofast)
								BPPrintMessage(1,odInfo,"Continuous? kobj = %d m = %d p = %d level = %d id = %ld i = %d\n",kobj,(int)m,(int)p,level,id,i);
							if((*((*p_contparameters)[level].values))[i].active) {
								iscontinuous = TRUE;
								if(i <= IPANORAMIC) isMIDIcontinuous = TRUE;
								if(trace_toofast) BPPrintMessage(1,odInfo,"-> yes\n");
								break;
								}
							}
						// BPPrintMessage(0,odInfo,"§@§ GetSymbolicDuration() m = %d, p = %d, speed = %.2f, scale = %.2f, level = %d, foundendconcatenation = %d, id = %ld\n",m,p,speed,scale,level,foundendconcatenation,id);
						objectduration = GetSymbolicDuration(TRUE,*pp_buff,m,p,id,speed,scale,channel,instrument,part,foundendconcatenation,level); // 2028-08-30
						if(iscontinuous) {
							if(trace_toofast) 
								BPPrintMessage(1,odInfo,"iscontinuous -> objectduration = %ld\n",(long)objectduration);
							// BPPrintMessage(0,odInfo,"§@§ (*p_contparameters)[%d].number = %d, objectduration = %.2f\n",level,(*p_contparameters)[level].number,objectduration);
							for(i = 0; i < (*p_contparameters)[level].number; i++) {
								// BPPrintMessage(0,odInfo,"§@§ UpdateParameter(%i), level = %d\n",i,level);
								UpdateParameter(i,p_contparameters,level,objectduration);
								}
							}
						}
					}
				if((m == T25 || m == T9 || m == T4 || ((m == T3 || m == T47) && (p > 1 || (p == 1 && ShowAllObjects))) || objectduration > 1. || isMIDIcontinuous) && !foundendconcatenation) {
					// Non-empty sound-object or time pattern or variable or simple note
					// p > 1 implies that silences won't be played as objects except if isMIDIcontinuous  2026-03-20
					// 2026-11-10: in "Show all objects" mode, a silence is an object again, so that DrawItem() shows it on the objects graphic.
					// It is inaudible, and the outputs are unchanged (item #1 "C4 - D4" of -da.bad_graphic) - fixed by Claude
					skipzeros = FALSE;
					add_zeros = TRUE; // 2025-01-16
					kobj++; (*p_numberobjects) = kobj;
					ShowProgress(kobj);
					ip = Class((*p_im)[nseq]);
					if(p == 1 && trace_toofast) BPPrintMessage(1,odInfo,"This silence is a specific object (1)\n");
					if(trace_diagram) 
						BPPrintMessage(1,odInfo,"@ nseq = %ld, (*p_im)[nseq] = %ld, kobj = %ld, m = %d, p = %d, ip = %ld, objectduration = %ld\n",(long)nseq,(long)(*p_im)[nseq],(long)kobj,m,p,(long)ip,(long)objectduration);
					if(AttachObjectLists(kobj,nseq,p_waitlist,p_scriptlist,&newswitch,currswitchstate)
						== ABORT) goto ENDDIAGRAM;
					if(Plot(INTIME,&nseqplot,&iplot,&overstrike,FALSE,p_nmax,p_maxcol,p_im,
						p_Seq,&nseq,maxseqapprox,ip,kobj) != OK) goto ENDDIAGRAM;
					if(trace_toofast) BPPrintMessage(0,odInfo,"Plot nseq = %ld, nseqplot = %ld, kobj = %ld, iplot = %ld, tie = %d foundendconcatenation = %d m = %d p = %d ip = %ld\n",(long)nseq,(long)nseqplot,(long)kobj,(long)iplot,(int)tie,(int)foundendconcatenation,m,p,(long)ip);
					if(overstrike) {
						kobj--;
						(*p_numberobjects) = kobj;
						if((m != T3 && m != T47) || p != 1) number_skipped++;
						}
					(*p_maxcol)[nseq] = ip;
					switch(m) {
						case T3:
						case T47:
							if(p > 1) foundobject = TRUE; // Sound object or remaining variable
							break;
						case T4: // Variable 2026-03-20 (probably useless)
							foundobject = TRUE;
							break;
						case T9: // Time pattern
							p += Jbol;
							break;
						case T25: // Simple note
							p += 16384;
							break;
						}
					if(!overstrike) {
						(*p_Instance)[kobj].object = p;
					//	BPPrintMessage(0,odInfo,"§§§ kobj = %d, j = %d\n",kobj,p);
						}
					currentparameters.currvel = startvel + (velincrement * ibeatsvel
						/ maxbeatsvel);
					currentparameters.currarticul = startarticul
						+ (articulincrement * ibeatsarticul / maxbeatsarticul);
					currentparameters.currtranspose = starttranspose
						+ (transposeincrement * ibeatstranspose / maxbeatstranspose);
					currentparameters.map0.p1 = startmap.p1
						+ (mapincrement.p1 * ibeatsmap / maxbeatsmap);
					currentparameters.map0.q1 = startmap.q1
						+ (mapincrement.q1 * ibeatsmap / maxbeatsmap);
					currentparameters.map0.p2 = startmap.p2
						+ (mapincrement.p2 * ibeatsmap / maxbeatsmap);
					currentparameters.map0.q2 = startmap.q2
						+ (mapincrement.q2 * ibeatsmap / maxbeatsmap);
					if(currentparameters.mapmode == CONTINUOUS) {
						ibeatsmap += objectduration;
						// BPPrintMessage(1,odInfo,"ibeatsmap = %d objectduration = %d\n",ibeatsmap,objectduration);
						currentparameters.map1.p1 = startmap.p1
							+ (mapincrement.p1 * ibeatsmap / maxbeatsmap);
						currentparameters.map1.q1 = startmap.q1
							+ (mapincrement.q1 * ibeatsmap / maxbeatsmap);
						currentparameters.map1.p2 = startmap.p2
							+ (mapincrement.p2 * ibeatsmap / maxbeatsmap);
						currentparameters.map1.q2 = startmap.q2
							+ (mapincrement.q2 * ibeatsmap / maxbeatsmap);
						ibeatsmap -= objectduration;
						}
					else currentparameters.map1 = currentparameters.map0;

					if(!overstrike) {
						if((result=SetObjectParams(TRUE,level,nseq,kobj,p,&currentparameters,p_contparameters,h_table)) != OK)
							goto ENDDIAGRAM;
						}
					for(i=0; i < (*p_contparameters)[level].number; i++) {
						if((*((*p_contparameters)[level].values))[i].active) {
							if((*((*p_contparameters)[level].values))[i].increment == 0) {
							//	BPPrintMessage(1,odInfo,"§§§ active = FALSE for i = %d\n",i);
								(*((*p_contparameters)[level].values))[i].active = FALSE;
								}
							}
						}
					if(toofast && !overstrike) {
					// Sequence is too fast, we'll store proper duration nevertheless
					// We'll get the symbolic duration excluding '&' concatenation
						objectduration
							= GetSymbolicDuration(YES,*pp_buff,m,p,id,speed,
								scale,channel,instrument,part,foundendconcatenation,level);
					//	BPPrintMessage(1,odInfo,"@@ m = %d, p = %d, objectduration = %.2f\n",m,p,objectduration);
						numberzeros = objectduration - prodtempo;
				/*		if(numberzeros >= 1.)
							BPPrintMessage(1,odInfo,"PutZeros(1) id = %ld m = %d p = %d toofast = %d objectduration = %.1f (*p_im)[nseq]/Kpress = %.1f kobj = %d maxseqapprox = %.0f numberzeros = %.0f numberzeros/Kpress = %.0f\n",id,m,p,(int)toofast,objectduration,(*p_im)[nseq]/Kpress,kobj,maxseqapprox,numberzeros,(numberzeros/Kpress)); */
						if(trace_toofast) BPPrintMessage(1,odInfo,"-> toofast GetSymbolicDuration() nseq = %ld, nseqplot = %ld, level = %ld m = %ld p = %ld (key #%d), objectduration = %ld numberzeros = %.2f speed = %.2f prodtempo = %.2f scale = %.2f id = %ld\n",(long)nseq,(long)nseqplot,(long)level,(long)m,(long)p,(p - 16384),(long)objectduration,numberzeros,speed,prodtempo,scale,id);
						if(PutZeros(nseq,toofast,p_im,p_maxcol,maxseqapprox,numberzeros,p_nmax,0) != OK)
							goto ENDDIAGRAM;
						skipzeros = TRUE;
						ibeatsvel += objectduration;
						ibeatsarticul += objectduration;
						ibeatsmap += objectduration;
						ibeatstranspose += objectduration;
						(*p_currobject)[level] += objectduration;
						for(i=0; i < (*p_contparameters)[level].number; i++)
							IncrementParameter(i,p_contparameters,level,objectduration);
						(*p_im)[nseq] -= (Kpress - 1.);
						if((*p_im)[nseq] < 0.) (*p_im)[nseq] = 0.; // 2024-07-13
					/*	if(old_toofast && !toofast) (*p_im)[nseq] += objectduration;
						else (*p_im)[nseq] -= (Kpress - 1.); // 2024-01-14 */
						(*p_maxcol)[nseq] = Class((*p_im)[nseq]);
					//	if(speed/scale > max_tempo_in_skipped_object) max_tempo_in_skipped_object = speed/scale;
						if(tempo != speed/scale) BPPrintMessage(1,odError,"=> ERROR tempo = %.3f speed/scale = %.3f\n",(double)tempo,(double)speed/scale);
						if(tempo > max_tempo_in_skipped_object) max_tempo_in_skipped_object = tempo; // Fixed by BB 2021-03-26
						if(trace_toofast) BPPrintMessage(1,odInfo,"---> toofast m = %d p = %d (key #%d), nseq = %ld, speed = %.0f, scale = %.0f, objectduration = %.0f, Prod = %.0f, tempomax = %.0f, prodtempo = %.0f, (*p_im)[%d] = %.0f, maxcol[nseq] = %ld\n",m,p,(p - 16384),(long)nseq,speed,scale,objectduration,Prod,tempomax,prodtempo,nseq,(*p_im)[nseq],(long)(*p_maxcol)[nseq]);
		//				toofast = (tempo > tempomax || tempo == 0.); // 2025-01-14
						if(toofast) old_toofast = TRUE;
						else old_toofast = FALSE;
						goto NEXTTOKEN;
						}
					}
				else {
					ip = Class((*p_im)[nseq]);
					if(foundendconcatenation && p > 1 && (*p_maxcol)[nseq] < ip) {
						// 2026-11-09: an end tie without its start, such as "&E4" in "C4 D4 &E4", is ignored but keeps its time slot.
						// Otherwise its column was lost at the end of the line, and a correction factor of 1.5 was applied
						// (items #4, #5 and #6 of -da.checkTies). Nothing is plotted, because the pairing of ties in this function
						// may wrongly take a bound end tie for an orphan, and a silence plotted at ip could cut the prolongation
						// of another note (C3 in -gr.Watch_What_Happens) - fixed by Claude
						(*p_maxcol)[nseq] = ip;
						}
					if(p == 1 && ((*p_waitlist)[nseq] != NULL || (*p_scriptlist)[nseq] != NULL || newswitch || isMIDIcontinuous)) {
						// Silence becomes a specific object because it has attached info
						kobj++;
						(*p_numberobjects) = kobj;
						ShowProgress(kobj);
						if(trace_toofast) BPPrintMessage(1,odInfo,"This silence is a specific object (2)\n");
						if(AttachObjectLists(kobj,nseq,p_waitlist,p_scriptlist,&newswitch,currswitchstate)
							== ABORT) goto ENDDIAGRAM;
						if(Plot(INTIME,&nseqplot,&iplot,&overstrike,FALSE,p_nmax,p_maxcol,p_im,p_Seq,
							&nseq,maxseqapprox,ip,kobj)!= OK) goto ENDDIAGRAM;
						(*p_maxcol)[nseq] = ip;
						if(overstrike) {
							kobj--;
							(*p_numberobjects) = kobj;
							}
						else {
							(*p_Instance)[kobj].object = p;
							if((result=SetObjectParams(TRUE,level,nseq,kobj,p,&currentparameters,p_contparameters,h_table)) != OK) goto ENDDIAGRAM;
							}
						for(i=0; i < (*p_contparameters)[level].number; i++) {
							if((*((*p_contparameters)[level].values))[i].active) {
								if((*((*p_contparameters)[level].values))[i].increment == 0) {
									if(trace_toofast) BPPrintMessage(1,odInfo,"active = FALSE for i = %d\n",i);
									(*((*p_contparameters)[level].values))[i].active = FALSE;
									}
								}
							}
						}
					if((p == 0 && !skipzeros) || (p == 1 && m != T4)) {
						// Empty object or silence
					//	BPPrintMessage(1,odInfo,"--> toofast = %d m = %d p = %d, Kpress = %.0f speed = %.0f scale = %.0f Prod = %.0f tempomax = %.0f tempo = %.0f prodtempo = %.0f, (*p_im)[%d] = %.0f, maxcol[nseq] = %ld part_of_ip = %.0f\n",(int)toofast,m,p,(double)Kpress,(double)speed,(double)scale,(double)Prod,(double)tempomax,(double)tempo,(double)prodtempo,(int)nseq,(double)(*p_im)[nseq],(long)(*p_maxcol)[nseq],(double)part_of_ip);
				//		if(!new_thing || (m != T3 && m != T47) || p != 0 || !toofast || just_done) {
						if((m != T3 && m != T47) || p != 0 || !toofast || just_done) {
							if(Plot(INTIME,&nseqplot,&iplot,&overstrike,FALSE,p_nmax,p_maxcol,p_im,p_Seq,&nseq,maxseqapprox,ip,p) != OK) goto ENDDIAGRAM;
							if(trace_toofast) BPPrintMessage(1,odInfo,"Plot(1) id = %ld m = %d p = %d ip = %.0f iplot = %.0f skipzeros = %d toofast = %d overstrike = %d (*p_im)[%d] = %.1f (*p_im)[nseq]/Kpress = %.1f kobj = %d maxseqapprox = %.0f Prod = %.0f tempo = %.0f nseq = %d nseqplot = %d (*p_maxcol)[nseq] = %.0f part_of_ip = %.0f\n",id,m,p,(double)ip,(double)iplot,(int)skipzeros,(int)toofast,overstrike,nseq,(*p_im)[nseq],(*p_im)[nseq]/Kpress,kobj,maxseqapprox,(double)Prod,(double)tempo,nseq,nseqplot,(double)ip,(double)part_of_ip);
							part_of_ip = 0.;
							(*p_maxcol)[nseq] = ip;
							}
						if(m == T3 && p == 0 && toofast) {
							// Check this process in -da.checkPoly
							part_of_ip += Kpress * tempomax / tempo;
							if(!just_done) (*p_im)[nseq] += (prodtempo - 1); // Fixed by BB 2021-03-28
						//	(*p_im)[nseq] += prodtempo;
							ip = Class((*p_im)[nseq]);
							old_toofast = FALSE;
							}
						else part_of_ip = Kpress;
						}
					else part_of_ip = Kpress;
					}
				}
			foundendconcatenation = FALSE;
		//	add_zeros = just_done = TRUE;
		//	if(add_zeros && ((m != T3 && m != T47) || p != 0 || !toofast || skipzeros || just_done)) {
		//	if(add_zeros && (!new_thing || (m != T3 && m != T47) || p != 0 || !toofast || skipzeros || just_done)) {
			if(add_zeros && ((m != T3 && m != T47) || p != 0 || !toofast || skipzeros || just_done)) {
				numberzeros = prodtempo - 1.;
				if(skipzeros) numberzeros = -1.;
				if(trace_diagram) BPPrintMessage(1,odInfo,"@ add zeros kobj = %ld, m = %ld p = %ld numberzeros = %.2f\n",(long)kobj,(long)m,(long)p,numberzeros);
				if(PutZeros(nseq,toofast,p_im,p_maxcol,maxseqapprox,numberzeros,p_nmax,0) != OK) goto ENDDIAGRAM;
			/*	if(numberzeros >= 1. && PutZeros(toofast,p_im,p_maxcol,nseq,maxseqapprox,numberzeros,p_nmax,kobj) != OK)
					goto ENDDIAGRAM; */
			//	if(numberzeros >= 1.) BPPrintMessage(1,odInfo,"PutZeros(2) id = %ld m = %d p = %d prodtempo = %.0f toofast = %d (*p_im)[%d] = %.1f (*p_maxcol)[nseq] = %.1f (*p_im)[nseq]/Kpress = %.1f kobj = %d maxseqapprox = %.0f Prod = %.0f tempo = %.0f numberzeros = %.0f numberzeros/Kpress = %.0f\n",(long)id,m,p,(double)prodtempo,(int)toofast,(int)nseq,(double)(*p_im)[nseq],(double)(*p_maxcol)[nseq],(double)(*p_im)[nseq]/Kpress,(int)kobj,(double)maxseqapprox,(double)Prod,(double)tempo,(double)numberzeros,(double)(numberzeros/Kpress));
				}
			just_done = FALSE;
			
			if(m != T3 && m != T47 && m != T9 && m != T25 && m != T4) {
				BPPrintMessage(0,odError,"=> Err. FillPhaseDiagram(). m != T3 && m != T47 && m != T9 && m != T25 && m != T4\n");
				goto NEXTTOKEN;
				}
			if(trace_diagram) BPPrintMessage(0,odError,"numberzeros = %.2f\n",numberzeros);
			if(numberzeros >= 0) numberzeros += 1.; // This is the total duration: zeros + note
			if(numberzeros < 1.) {
				// Too fast sequence
				if(nseq < Maxconc) {
					(*p_im)[nseq] -= Kpress;
					(*p_maxcol)[nseq] = Class((*p_im)[nseq]);
					}
				// Plot() will attempt to overstrike the current object, but seeing it, it will jump to another value of nseq
				goto NEXTTOKEN;
				}
			ibeatsvel += numberzeros;
			ibeatsarticul += numberzeros;
			ibeatsmap += numberzeros;
			ibeatstranspose += numberzeros;
			(*p_currobject)[level] += numberzeros;
			for(i=0; i < (*p_contparameters)[level].number; i++)
				IncrementParameter(i,p_contparameters,level,numberzeros);
			goto NEXTTOKEN;
			}
	//	if(m == T7 && ((p > 16383) || (p < Jbol && ((*p_MIDIsize)[p] > ZERO || (*p_CsoundSize)[p] > ZERO)))) {
		if(m == T7 && ((p > 16383) || (p < Jbol))) { // 2026-03-20
			// Out-time object or out-time simple note
			skipzeros = FALSE;
	//		if(p > 16383 || (p > 1 && ((*p_MIDIsize)[p] > ZERO || (*p_CsoundSize)[p] > ZERO))) {
			if(p > 1) {
				// Sound-object or simple note
				kobj++;
				(*p_numberobjects) = kobj;
				ShowProgress(kobj);
				(*p_Instance)[kobj].object = - p;
				if(AttachObjectLists(kobj,nseq,p_waitlist,p_scriptlist,&newswitch,
					currswitchstate) == ABORT) goto ENDDIAGRAM;
		//		ip = Class((*p_im)[nseq] + prodtempo);
				ip = Class((*p_im)[nseq] + 1); // 2026-03-20
				if(Plot(OUTTIME,&nseqplot,&iplot,&overstrike,FALSE,p_nmax,p_maxcol,p_im,p_Seq,
						&nseq,maxseqapprox,ip,kobj) != OK) {
					goto ENDDIAGRAM;
					}
			//	(*p_maxcol)[nseq]--;
				if(overstrike) {
					kobj--;
					(*p_numberobjects) = kobj;
					}
				if((*p_contparameters)[level].number > 0) {
					for(i=0; i < (*p_contparameters)[level].number; i++) {
						UpdateParameter(i,p_contparameters,level,ZERO);
						} 
					}
				currentparameters.currvel = startvel + (velincrement * ibeatsvel / maxbeatsvel);
				currentparameters.currarticul = startarticul + (articulincrement * ibeatsarticul / maxbeatsarticul);
				currentparameters.currtranspose = starttranspose + (transposeincrement * ibeatstranspose / maxbeatstranspose);
				
				currentparameters.map0.p1 = startmap.p1
					+ (mapincrement.p1 * ibeatsmap / maxbeatsmap);
				currentparameters.map0.q1 = startmap.q1
					+ (mapincrement.q1 * ibeatsmap / maxbeatsmap);
				currentparameters.map0.p2 = startmap.p2
					+ (mapincrement.p2 * ibeatsmap / maxbeatsmap);
				currentparameters.map0.q2 = startmap.q2
					+ (mapincrement.q2 * ibeatsmap / maxbeatsmap);
				currentparameters.map1 = currentparameters.map0;
				
				if(!overstrike) {
					if((result=SetObjectParams(TRUE,level,(nseqplot-1),kobj,p,
							&currentparameters,p_contparameters,h_table)) != OK)
						goto ENDDIAGRAM;
					}
				for(i=0; i < (*p_contparameters)[level].number; i++) {
					if((*((*p_contparameters)[level].values))[i].active) {
						if((*((*p_contparameters)[level].values))[i].increment == 0) {
					//		BPPrintMessage(1,odInfo,"active = FALSE for i = %d\n",i);
							(*((*p_contparameters)[level].values))[i].active = FALSE;
							}
						}
					}
				}
	DONEOUTTIMEOBJECT:
	//		nseq = nseqmem;
			oldp = -1;
			goto NEXTTOKEN;
			}
		if(trace_diagram) 
			BPPrintMessage(1,odInfo,"FillPhaseDiagram() m = %d p = %d level = %ld\n",m,p,(long)level);
		switch(m) {
			case T0:
				switch(p) {
					case 12:			// '{'
					case 22:
					//	BPPrintMessage(1,odInfo,"\nFillPhaseDiagram() { m = %d p = %d level = %d, number = %d\n",m,p,level,(*p_contparameters)[level].number);
						skipzeros = add_zeros = FALSE;
						if(trace_toofast) BPPrintMessage(1,odInfo,"{\n");
						for(i = 0; i < (*p_contparameters)[level].number; i++) {
							UpdateParameter(i,p_contparameters,level,ZERO);
							}
						if(CopyContinuousParameters(p_contparameters,level,p_contparameters,level+1) != OK) goto ENDDIAGRAM;
						level++;
						if(trace_parameters)
							for(i = 0; i < (*p_contparameters)[level].number; i++) {
								BPPrintMessage(1,odInfo,"&@& i = %d active = %d, level = %d\n",i,(*((*p_contparameters)[level].values))[i].active,level);
								}
						if(level >= Maxlevel) {
							BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). level >= Maxlevel");
							goto ENDDIAGRAM;
							}	
						if(CopyContinuousParameters(p_contparameters,level,p_deftcontparameters,level) != OK) goto ENDDIAGRAM;
						// 2026-12-03 Values written before '{' are fresh for the first objects of its fields, not for those after '}' - fixed by Claude
						for(i = 0; i < (*p_contparameters)[level-1].number; i++)
							(*((*p_contparameters)[level-1].values))[i].fresh = FALSE;
						CopySavedChannelParameters(level-1,FALSE,level,FALSE);	// 2026-11-08 - fixed by Claude
						CopySavedChannelParameters(level,FALSE,level,TRUE);
						(*p_deftvelincrement)[level] = velincrement;
						(*p_deftstartvel)[level] = startvel;
						(*p_deftrndvel)[level] = rndvel;
						(*p_deftvelcontrol)[level] = velcontrol;
						(*p_deftibeatsvel)[level] = ibeatsvel;
						(*p_deftmaxbeatsvel)[level] = maxbeatsvel;
						
						(*p_deftarticulincrement)[level] = articulincrement;
						(*p_deftstartarticul)[level] = startarticul;
						(*p_deftibeatsarticul)[level] = ibeatsarticul;
						(*p_deftmaxbeatsarticul)[level] = maxbeatsarticul;
						
						(*p_deftmapincrement)[level] = mapincrement;
						(*p_deftstartmap)[level] = startmap;
						(*p_deftibeatsmap)[level] = ibeatsmap;
						(*p_deftmaxbeatsmap)[level] = maxbeatsmap;
						
						(*p_defttransposeincrement)[level] = transposeincrement;
						(*p_deftstarttranspose)[level] = starttranspose;
						(*p_deftibeatstranspose)[level] = ibeatstranspose;
						(*p_deftmaxbeatstranspose)[level] = maxbeatstranspose;
						
						(*p_deftxpandval)[level] = currentparameters.xpandval;
						(*p_deftxpandkey)[level] = currentparameters.xpandkey;
						
						if((*p_deftxpandkey)[level] > -1)
							orgval = (*p_NumberConstant)[(*p_deftxpandval)[level]];
						else orgval = 1.;
						
						(*p_deftnseq)[level] = nseq;
						
						for(i = 0; i < (*p_contparameters)[level].number; i++) {
							if(trace_parameters) BPPrintMessage(1,odInfo,"before SetVariation() i = %d active = %d, level = %d\n",i,(*((*p_contparameters)[level].values))[i].active,level);
							if((*((*p_contparameters)[level].values))[i].active) {
								if(SetVariation(-1,p_deftcurrentparameters,&currentparameters,p_contparameters,level,i,id,*pp_buff,speed,scale,&endval,&mapendvalue,&maxbeats,h_table) != OK)
									goto ENDDIAGRAM;
								if(trace_parameters) BPPrintMessage(1,odInfo,"SetVariation(2) i = %d maxbeats = %d endval = %ld\n",i,maxbeats,(long)endval);
								}
							}
						(*p_deftcurrentparameters)[level] = currentparameters;
						
						(*p_currobject)[level] = (*p_objectsfound)[level] = 0.;
						(*p_seq)[level] = 0;
						
						(*p_origin)[level] = (*p_im)[nseq];
						(*p_im)[nseq] = (*p_origin)[level];
						oldp = -1;
						goto NEXTTOKEN;
						break;
					case 13:					// '}'
					case 23:
						skipzeros = add_zeros = FALSE;
						if(trace_parameters) BPPrintMessage(1,odInfo,"}\n");
						if(level >= Maxlevel) {
							BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). level >= Maxlevel");
							goto ENDDIAGRAM;
							}
						inext = (*p_im)[nseq];
						classofinext = Class(inext);
						
						nseq = (*p_deftnseq)[level] - 1;
						// (*p_maxcol)[nseq] must be checked because of concatenated time-objects
						while((++nseq) <= (*p_nmax) && (*p_maxcol)[nseq] > classofinext);
						if(nseq >= Minconc) {
							BPPrintMessage(1,odError,"=> Formula too complex (case 1)\n");
							Panic = TRUE;
							goto ENDDIAGRAM;
							}
						if(nseq > (*p_nmax)) {
							BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). nseq > (*p_nmax) after '}'\n");
							if((gotnewline=MakeNewLineInPhaseTable(nseq,p_nmax,p_im,maxseqapprox,p_maxcol))
									!= OK) {
								if(gotnewline == ABORT) goto ENDDIAGRAM;
								goto NEXTTOKEN;
								}
							}
						(*p_im)[nseq] = inext;
						
						if((*p_seq)[level] == 0)
							(*p_objectsfound)[level] = (*p_currobject)[level];
						objectsfound = (*p_objectsfound)[level];
						(*p_currobject)[level-1] += objectsfound;
						
						currentparameters = (*p_deftcurrentparameters)[level];
						
						velincrement = (*p_deftvelincrement)[level];
						startvel = (*p_deftstartvel)[level];
						rndvel = (*p_deftrndvel)[level];
						velcontrol = (*p_deftvelcontrol)[level];
						ibeatsvel = (*p_deftibeatsvel)[level] + objectsfound;
						maxbeatsvel = (*p_deftmaxbeatsvel)[level];
						
						articulincrement = (*p_deftarticulincrement)[level];
						startarticul = (*p_deftstartarticul)[level];
						ibeatsarticul = (*p_deftibeatsarticul)[level] + objectsfound;
						maxbeatsarticul = (*p_deftmaxbeatsarticul)[level];
						
						mapincrement = (*p_deftmapincrement)[level];
						startmap = (*p_deftstartmap)[level];
						ibeatsmap = (*p_deftibeatsmap)[level] + objectsfound;
						maxbeatsmap = (*p_deftmaxbeatsmap)[level];
						
						transposeincrement = (*p_defttransposeincrement)[level];
						starttranspose = (*p_deftstarttranspose)[level];
						ibeatstranspose = (*p_deftibeatstranspose)[level] + objectsfound;
						maxbeatstranspose = (*p_deftmaxbeatstranspose)[level];
						
				/*		currentparameters.xpandval = (*p_deftxpandval)[level];
						currentparameters.xpandkey = (*p_deftxpandkey)[level]; */
						
						level--;
						
						if((*p_deftxpandkey)[level] > -1)
							orgval = (*p_NumberConstant)[(*p_deftxpandval)[level]];
						else orgval = 1.;
						
						for(i = 0; i < (*p_contparameters)[level].number; i++)
							IncrementParameter(i,p_contparameters,level,objectsfound);
						
						oldp = -1;
						goto NEXTTOKEN;
						break;
						
					case 14:				// ','
				//		BPPrintMessage(0,odInfo,"\nFillPhaseDiagram() , m = %d p = %d level = %ld\n",m,p,(long)level);
						skipzeros = add_zeros = FALSE;
						inext = (*p_origin)[level];
						classofinext = Class(inext);
						if(trace_toofast) BPPrintMessage(1,odInfo,",\n");
						if(trace_diagram) BPPrintMessage(1,odInfo,"nseq = %ld level = %ld Minconc = %ld inext = %.0f classofinext = %ld\n",(long)nseq,(long)level,(long)Minconc,(double)inext,(long)classofinext);
						
						// (*p_maxcol)[nseq] must be checked because of concatenated time-objects
						if(trace_diagram) BPPrintMessage(1,odInfo,"@@ (*p_maxcol)[%ld + 1] = %ld\n",(long)nseq,(long)(*p_maxcol)[nseq+1]);
						while((++nseq) <= (*p_nmax) && (*p_maxcol)[nseq] > classofinext);
						if(nseq >= Minconc) {
							Panic = TRUE;
							BPPrintMessage(1,odError,"=> Formula too complex (case 2)\n"); // BB 2021-01-29
							BPPrintMessage(1,odError,"nseq = %ld Minconc = %ld classofinext = %ld inext = %.0f\n",(long)nseq,(long)Minconc,(long)classofinext,inext);
							goto ENDDIAGRAM;
							}
						if(nseq > (*p_nmax)) {
							BPPrintMessage(1,odError,"\n=> Error 3 FillPhaseDiagram(). nseq > (*p_nmax) after ','");
							if((gotnewline=MakeNewLineInPhaseTable(nseq,p_nmax,p_im,maxseqapprox,p_maxcol))
									!= OK) {
								if(gotnewline == ABORT) goto ENDDIAGRAM;
								goto NEXTTOKEN;
								}
							}
	NEWSEQUENCE:
						(*p_im)[nseq] = inext;
						
						currentparameters = (*p_deftcurrentparameters)[level];
						
						CopyContinuousParameters(p_deftcontparameters,level,p_contparameters,level);
						CopySavedChannelParameters(level,TRUE,level,FALSE);	// 2026-11-08 - fixed by Claude

						velincrement = (*p_deftvelincrement)[level];
						startvel = (*p_deftstartvel)[level];
						rndvel = (*p_deftrndvel)[level];
						velcontrol = (*p_deftvelcontrol)[level];
						ibeatsvel = (*p_deftibeatsvel)[level];
						maxbeatsvel = (*p_deftmaxbeatsvel)[level];
						
						articulincrement = (*p_deftarticulincrement)[level];
						startarticul = (*p_deftstartarticul)[level];
						ibeatsarticul = (*p_deftibeatsarticul)[level];
						maxbeatsarticul = (*p_deftmaxbeatsarticul)[level];
						
						mapincrement = (*p_deftmapincrement)[level];
						startmap = (*p_deftstartmap)[level];
						ibeatsmap = (*p_deftibeatsmap)[level];
						maxbeatsmap = (*p_deftmaxbeatsmap)[level];
						
						transposeincrement = (*p_defttransposeincrement)[level];
						starttranspose = (*p_deftstarttranspose)[level];
						ibeatstranspose = (*p_deftibeatstranspose)[level];
						maxbeatstranspose = (*p_deftmaxbeatstranspose)[level];

				/*		currentparameters.xpandval = (*p_deftxpandval)[level];
						currentparameters.xpandkey = (*p_deftxpandkey)[level]; */
						
				/*		if((*p_deftxpandkey)[level] > -1)
							orgval = (*p_NumberConstant)[(*p_deftxpandval)[level]];
						else orgval = 1.; */
						
						for(i=0; i < (*p_contparameters)[level].number; i++) {
							if((*((*p_contparameters)[level].values))[i].active) {
								UpdateParameter(i,p_contparameters,level,ZERO);
								if(SetVariation(-1,p_deftcurrentparameters,&currentparameters,p_contparameters,
										level,i,id,*pp_buff,speed,scale,&endval,&mapendvalue,
										&maxbeats,h_table) != OK)
									goto ENDDIAGRAM;
								if(trace_toofast) BPPrintMessage(1,odInfo,"SetVariation(3) i = %d  maxbeats = %d endval = %ld\n",i,maxbeats,(long)endval);
								}
							}
						
						if((*p_seq)[level] == 0) (*p_objectsfound)[level] = (*p_currobject)[level];
						
						(*p_seq)[level]++;
						(*p_currobject)[level] = 0.;
						
						oldp = -1;
						goto NEXTTOKEN;
						break;
						
					case 11:				// '/' speed up
						skipzeros = FALSE;
						speed = GetScalingValue((*pp_buff),id);
						if(speed < 1.) goto ENDDIAGRAM;
						if(scale != 0.) {
							tempo = speed / scale;
							prodtempo = (Prod / tempo);
							}
						else tempo = prodtempo = 0.;
						if(trace_toofast) BPPrintMessage(1,odInfo,"# id = %ld scale = %.2f speed = %.2f tempo = %.2f prodtempo = %.2f\n",id,scale,speed,tempo,prodtempo);
						toofast = (tempo > tempomax || tempo == 0.);
						id += 4;
						oldp = -1;
						goto NEXTTOKEN;
						break;
						
					case 25:				// '\' speed down
						skipzeros = FALSE;
						speed = GetScalingValue((*pp_buff),id);
						if(speed < 1.) goto ENDDIAGRAM;
						speed = 1. / speed;
						if(scale != 0.) {
							tempo = speed / scale;
							prodtempo = (Prod / tempo);
							}
						else tempo = prodtempo = 0.;
						if(trace_toofast) BPPrintMessage(1,odInfo,"## id = %ld scale = %.2f speed = %.2f tempo = %.2f prodtempo = %.2f\n",id,scale,speed,tempo,prodtempo);
						toofast = (tempo > tempomax || tempo == 0.);
						id += 4;
						oldp = -1;
						goto NEXTTOKEN;
						break;
						
					case 21:				// '*' scale up
						skipzeros = FALSE;
						scale = GetScalingValue((*pp_buff),id);
						if(scale != 0.) {
							tempo = speed / scale;
							prodtempo = (Prod / tempo);
							}
						else tempo = prodtempo = 0.;
						if(trace_toofast) BPPrintMessage(1,odInfo,"### id = %ld scale = %.2f speed = %.2f tempo = %.2f prodtempo = %.2f\n",id,scale,speed,tempo,prodtempo);
						toofast = (tempo > tempomax || tempo == 0.);
						id += 4;
						oldp = -1;
						goto NEXTTOKEN;
						break;
						
					case 24:				// '**' scale down
						skipzeros = FALSE;
						s = GetScalingValue((*pp_buff),id);
						if(s < 1.) goto ENDDIAGRAM;
						scale = 1. / s;
						if(scale < InvMaxTempo) scale = 0.;
						if(scale != 0.) {
							tempo = speed / scale;
							prodtempo = (Prod / tempo);
							}
						else tempo = prodtempo = 0.;
						if(trace_toofast) BPPrintMessage(1,odInfo,"#### prodtempo = %ld\n",(long)prodtempo);
						toofast = (tempo > tempomax || tempo == 0.);
						id += 4;
						oldp = -1;
						goto NEXTTOKEN;
						break;
						
					case 19:			// '&' preceding terminal symbol
		//				if(level >= Maxlevel) goto NEXTTOKEN;
						skipzeros = FALSE;
						if(trace_diagram)
							BPPrintMessage(1,odInfo,"'&' preceding id = %ld nseq = %ld level = %ld\n",(long)id,(long)nseq,(long)level);
						foundendconcatenation = TRUE;
						goto NEXTTOKEN;
						break;
						
					case 18:				// '&' following terminal or simple note
						if(foundendconcatenation) {
							if(trace_diagram) BPPrintMessage(1,odInfo,"foundendconcatenation -> goto NEXTTOKEN\n");
							goto NEXTTOKEN;
							}
						skipzeros = FALSE;
						inext = (*p_im)[nseq];
						classofinext = Class(inext);
						
						if((oldm != T3 && oldm != T47 && oldm != T25) || oldp < 1 || id < 2L) {
							my_sprintf(Message,"=> Concatenation '&' should follow a sound-object or simple note. One of them is misplaced");
							BPPrintMessage(1,odError,Message);
							goto NEXTTOKEN;
							}
						if(trace_toofast) BPPrintMessage(1,odInfo,"GetSymbolicDuration() '&' following terminal nseq = %ld level = %ld m = %ld p = %ld speed = %.2f scale = %.2f id = %ld kobj = %d\n",(long)nseq,(long)level,(long)oldm,(long)oldp,speed,scale,id,(int)kobj);
						numberzeros
							= GetSymbolicDuration(NO,*pp_buff,oldm,oldp,id-2L,speed,
								scale,channel,instrument,part,foundendconcatenation,level) - prodtempo;
						if(trace_diagram || trace_toofast) 
							BPPrintMessage(1,odInfo,"End GetSymbolicDuration() numberzeros = %.2f\n",numberzeros);
						if(numberzeros < 0.) numberzeros = 0.;
								
						if(PutZeros(nseq,toofast,p_im,p_maxcol,maxseqapprox,numberzeros,p_nmax,0) != OK) goto ENDDIAGRAM; // 2025-01-16
						
						if(oldm == T25) {
							if((*(p_Tie_note[channel]))[oldp] < 100) (*(p_Tie_note[channel]))[oldp]++; // Added by BB 2021-02-07, counter since 2026-11-13
							if(trace_toofast) BPPrintMessage(1,odInfo,"Found tied note p = %d\n",(int)oldp);
							}
						else if(instrument >= 0 && instrument < MAXINSTRUMENTS && (oldm == T3 || oldm == T47)) {
							if((*(p_Tie_event[instrument]))[oldp] < 100) (*(p_Tie_event[instrument]))[oldp]++; // Counter since 2026-11-13
							}
					
						while((++nseq) <= (*p_nmax) && (*p_maxcol)[nseq] > classofinext);
						if(nseq >= Minconc) {
							Panic = TRUE; {
								BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). nseq >= Minconc after '&'");
								goto ENDDIAGRAM;
								}
							goto NEWSEQUENCE;
							}
						if(nseq > (*p_nmax)) {
							if((gotnewline=MakeNewLineInPhaseTable(nseq,p_nmax,p_im,
									maxseqapprox,p_maxcol)) != OK) {
								if(gotnewline == ABORT) goto ENDDIAGRAM;
								goto NEXTTOKEN;
								}
							}
						(*p_im)[nseq] = inext;
						oldp = -1;
						goto NEXTTOKEN;
						break;
					}
				break;
			case T8:	// Synchronization tag
		//		if(nseq >= Maxconc) goto NEXTTOKEN;
	//			if(level >= Maxlevel) goto NEXTTOKEN;
				if((tag=(p_list**) GiveSpace(sizeof(p_list))) == NULL) goto ENDDIAGRAM;
				(**tag).x = p; (**tag).p = NULL;
				if((*p_waitlist)[nseq] == NULL) (*p_waitlist)[nseq] = tag;
				else {
					ptag = (*p_waitlist)[nseq];
					while((**ptag).p != NULL) ptag = (**ptag).p;
					(**ptag).p = tag;
					}
				break;
			case T10:	// Channel assignment _chan()
				currentparameters.currchan = value = FindValue(m,p,currentparameters.currchan);
				if(value == Infpos) goto ENDDIAGRAM;
				currentparameters.chanset = TRUE; // 2026-11-12 - fixed by Claude
				channel = roundf(value);
				// 2026-11-15 A channel assigned to an instrument in the Csound resource file cancels an instrument inherited
				// from an enclosing polymetric expression, and CscoreWrite() will use the assignment. An instrument set in the
				// same field keeps priority: "_ins(1) _chan(2) C4" is still played by instrument 1.
				// Previously "_ins(1) {C4, _chan(2) E4}" gave E4 to instrument 1 although channel 2 was assigned to instrument 3 - fixed by Claude
				if(channel > 0 && channel <= MAXCHAN && WhichCsoundInstrumentForChannel[channel] > 0
						&& currentparameters.currinstr > 0 && currentparameters.inslevel < level) {
					currentparameters.currinstr = instrument = 0;
					currentparameters.insset = FALSE;
					}
		//		if(trace_capture) BPPrintMessage(1,odInfo,"§§ channel = %d\n",channel);
				break;
			case T32:	// Instrument assignment _ins()
				value = (float) FindValue(m,p,currentparameters.currchan);
				currentparameters.currinstr = (int) value;
				currentparameters.inslevel = level;
				if(value == Infpos) goto ENDDIAGRAM;
				currentparameters.insset = TRUE; // 2026-11-12 - fixed by Claude
				instrument = roundf(value);
				// BPPrintMessage(0,odInfo,"@@@ instrument = %d, p = %ld\n",instrument,(long)p);
				break;
			case T46:	// Part assignment _part()
				currentparameters.currpart = value = FindValue(m,p,currentparameters.currchan);
				if(value == Infpos) goto ENDDIAGRAM;
				part = roundf(value);
			//	BPPrintMessage(1,odInfo,"@@@ part = %d, m = %d p = %d\n",part,m,p);
				break;
			case T44:	// _scale()
				currentparameters.scale = p % MAXSTRINGCONSTANTS;
				if(trace_scale)
					BPPrintMessage(1,odInfo,"FillPhaseDiagram() _scale() value = %ld\n",(long)value);
				if(currentparameters.scale > -1) {
					int i_scale = FindScale(currentparameters.scale);
					if(trace_scale) BPPrintMessage(1,odInfo,"This tonal scale will be used: #%d\n",i_scale);
					newkeyval = (p - currentparameters.scale) / MAXSTRINGCONSTANTS;
					if(DefaultScaleParam == -1) DefaultScaleParam = currentparameters.scale;
					}
				else newkeyval = DefaultBlockKey;
				if(trace_scale) 
					BPPrintMessage(1,odInfo,"newkeyval = %ld currentparameters.scale = %d\n",(long)newkeyval,currentparameters.scale);
				if(newkeyval < 0 || newkeyval > 127) {
					BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). newblockkey < 0 || newblockkey > 127");
					currentparameters.blockkey = DefaultBlockKey;
					}
				else if(currentparameters.scale > -1) {
					newval = (*p_NumberConstant)[newkeyval];
					if(newval == 0) newval = 60;
					if(newval < 0 || newval > 127) {	 
						BPPrintMessage(1,odError,"\n=> Error on block key in \"_scale()\" statement. It should be in range [0..127], or a note in your convention. Its default value will be used: %d\n",DefaultBlockKey);
						newval = DefaultBlockKey;
						}
					if(trace_scale) BPPrintMessage(1,odInfo,"blockkey = %ld\n",(long)newval);
					currentparameters.blockkey = newval;
					if(newval > 0) DefaultBlockKey = newval;
					}
				else currentparameters.blockkey = DefaultBlockKey;
				break;
			case T21:	// _pitchrange()
				PitchbendRange[currentparameters.currchan] = p;
				break;
			case T22:	// _pitchrate()
				PitchbendRate[currentparameters.currchan] = p;
				break;
			case T23:	// _modrate()
				ModulationRate[currentparameters.currchan] = p;
				break;
			case T24:	// _pressrate()
				PressRate[currentparameters.currchan] = p;
				break;
			case T27:	// _volumerate()
				VolumeRate[currentparameters.currchan] = p;
				break;
			case T30:	// _panrate()
				PanoramicRate[currentparameters.currchan] = p;
				break;
			case T28:	// _volumecontrol()
				VolumeControl[currentparameters.currchan] = value
					= FindValue(m,p,currentparameters.currchan);
				if(value == Infpos) goto ENDDIAGRAM;
				break;
			case T31:	// _pancontrol()
				PanoramicControl[currentparameters.currchan] = value
					= FindValue(m,p,currentparameters.currchan);
				if(value == Infpos) goto ENDDIAGRAM;
				break;
			case T14:	// Modulation assignment _mod()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				i = IMODULATION;
		//		i = FindParameterIndexAndCreateStorage(p_contparameters,level,i);
				if(i >= 0) {
					value = FindValue(m,p,currentparameters.currchan);
					if(value == Infpos) goto ENDDIAGRAM;
					SwitchParameterChannel(p_contparameters,level,i,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					if(AssignValue(i,value,0,level,p_numberobjects,p_deftcurrentparameters,&currentparameters,p_contparameters,id,pp_buff,tempo,scale,h_table) != OK)
							goto ENDDIAGRAM;
					}
				break;
			case T35:	// _value()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				paramnameindex = (p % 256);
				paramvalueindex = (p - paramnameindex) / 256;
				instrument = ParamNameIndexToInstrument[paramnameindex];
				paramindex = FindParameterIndexAndCreateStorage(p_contparameters,level,paramnameindex);
				if(paramindex >= 0) {
			//		BPPrintMessage(0,odInfo,"#&# paramnameindex = %d, paramindex = %d, instrument = %d, kobj = %d\n",paramnameindex,paramindex,instrument,kobj);
					if(instrument >= 0) {
						currentparameters.currinstr = instrument;
						currentparameters.inslevel = level;
						}
				//	(*p_Instance)[kobj].instrument = instrument;
					if(paramvalueindex >= (MyGetHandleSize((Handle)p_NumberConstant)
						/ sizeof(double))) {
						BPPrintMessage(1,odError,"=> Err FillPhaseDiagram(). paramvalueindex overflow\n");
						goto ENDDIAGRAM;
						}
					value = FindValue(m,p,currentparameters.currchan);
					if(trace_diagram) 
						BPPrintMessage(1,odInfo, "_value() paramnameindex = %d, paramindex = %d, value = %.3f\n",paramnameindex,paramindex,value);
					SwitchParameterChannel(p_contparameters,level,paramindex,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					if(AssignValue(paramindex,value,0,level,p_numberobjects,p_deftcurrentparameters,&currentparameters,p_contparameters,id,pp_buff,tempo,scale,h_table) != OK)
							goto ENDDIAGRAM;
					}
				break;
			case T15:	// Pitchbend assignment _pitchbend()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				i = IPITCHBEND;
		//		i = FindParameterIndexAndCreateStorage(p_contparameters,level,i);
				if(i >= 0) {
					value = FindValue(m,p,currentparameters.currchan);
					if(trace_diagram || trace_toofast) 
						BPPrintMessage(1,odInfo, "_pitchbend() i = %d value = %.3f\n",i,value);
					if(value == Infpos) goto ENDDIAGRAM;
					SwitchParameterChannel(p_contparameters,level,i,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					if(AssignValue(i,value,0,level,p_numberobjects,p_deftcurrentparameters,&currentparameters,
						p_contparameters,id,pp_buff,tempo,scale,h_table) != OK)
							goto ENDDIAGRAM;
					}
				break;
			case T16:	// Pressure assignment _press()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				i = IPRESSURE;
		//		i = FindParameterIndexAndCreateStorage(p_contparameters,level,i);
				if(i >= 0) {
					value = FindValue(m,p,currentparameters.currchan);
					if(value == Infpos) goto ENDDIAGRAM;
					SwitchParameterChannel(p_contparameters,level,i,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					if(AssignValue(i,value,0,level,p_numberobjects,p_deftcurrentparameters,&currentparameters,
						p_contparameters,id,pp_buff,tempo,scale,h_table) != OK)
							goto ENDDIAGRAM;
					}
				break;
			case T19:	// Volume assignment _volume()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				i = IVOLUME;
		//		i = FindParameterIndexAndCreateStorage(p_contparameters,level,i);
				if(i >= 0) {
					value = FindValue(m,p,currentparameters.currchan);
					if(value == Infpos) goto ENDDIAGRAM;
				//	BPPrintMessage(0,odInfo,"@## VOLUME = %.2F\n",value);
					SwitchParameterChannel(p_contparameters,level,i,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					if(AssignValue(i,value,p,level,p_numberobjects,p_deftcurrentparameters,&currentparameters,
						p_contparameters,id,pp_buff,tempo,scale,h_table) != OK)
							goto ENDDIAGRAM;
					}
				break;
			case T29:	// Panoramic assignment _pan()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				i = IPANORAMIC;
		//		i = FindParameterIndexAndCreateStorage(p_contparameters,level,i);
				if(i >= 0) {
					value = FindValue(m,p,currentparameters.currchan);
					if(value == Infpos) goto ENDDIAGRAM;
					SwitchParameterChannel(p_contparameters,level,i,currentparameters.currchan,h_table,TRUE);	// 2026-11-08 - fixed by Claude
					if(AssignValue(i,value,p,level,p_numberobjects,p_deftcurrentparameters,&currentparameters,
						p_contparameters,id,pp_buff,tempo,scale,h_table) != OK)
							goto ENDDIAGRAM;
					}
				break;
			case T26:	// Transpose assignment _transpose()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				value = FindValue(m,p,currentparameters.currchan);
				if(value == Infpos) goto ENDDIAGRAM;
				currentparameters.currtranspose = starttranspose
					= (*p_deftcurrentparameters)[level].currtranspose + value;
				currentparameters.transposefirst = TRUE;
				if(SetVariation(m,p_deftcurrentparameters,&currentparameters,p_contparameters,level,-1,id,*pp_buff,
						speed,scale,&endtranspose,&mapendvalue,&maxbeatstranspose,h_table) != OK)
					goto ENDDIAGRAM;
				ibeatstranspose = 0;
				if(maxbeatstranspose == 0 || currentparameters.transposemode == FIXMAPMODE) {
					maxbeatstranspose = 1; transposeincrement = 0;
					}
				else transposeincrement = endtranspose - starttranspose;
				break;
			case T40:	// _keyxpand
	//			if(level >= Maxlevel) goto NEXTTOKEN;
			//	currentparameters.xpandkey = p % 256;
				currentparameters.xpandkey = p % MAXSTRINGCONSTANTS;
				if(currentparameters.xpandkey < 0) {
					BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). xpandkey < 0");
					currentparameters.xpandkey = -1;
					}
				if(currentparameters.xpandkey > -1)
					newxpandval = (p - currentparameters.xpandkey) / MAXSTRINGCONSTANTS;
				else {
					newxpandval = 0;
	//				currentparameters.xpandkey = 0; 
					}
				if(newxpandval < 0 || newxpandval >= maxparam) {
					BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). newxpandval < 0 || newxpandval >= maxparam");
					newxpandval = 0;
					}
				if(currentparameters.xpandkey > -1
						&& currentparameters.xpandkey == (*p_deftcurrentparameters)[level].xpandkey) {
					newval = (*p_NumberConstant)[newxpandval];
					my_sprintf(line,"%.4f",orgval * newval);
					if((r=FixNumberConstant(line)) < 0) {
						result = ABORT;
						goto ENDDIAGRAM;
						}
					currentparameters.xpandval = r;
					}
				else currentparameters.xpandval = newxpandval;
				currentparameters.transposefirst = FALSE;
				break;
			case T41:	// Time fluctuation assignment _rndtime()
				currentparameters.randomtime = p;
				if((2 * p) > MaxDeltaTime) {
					MaxDeltaTime = 2 * p;
					BPPrintMessage(1,odInfo,"Max time of merged NoteOns = %ld ms, due to rndtime(%d)\n",MaxDeltaTime,p);
					}
				break;
			case T42:	// Reseed and reset random sequence _srand()
				currentparameters.seed = p;
				break;
			case T45:	// Capture input MIDI stream _capture()
				if(CsoundRT) {
					// 2026-12-30 Real-time Csound, SuperCollider and OSC: events are recorded by sendMIDIEvent() only while notes are sent to MIDI,
					// so the capture file contained only its header. It is no longer created - by Claude
					static int said_capture = FALSE;
					if(p > 0 && !said_capture) {
						BPPrintMessage(1,odError,"=> _capture(%d) is ignored: MIDI events are only captured in real-time MIDI, not in real-time Csound, SuperCollider or OSC\n",p);
						said_capture = TRUE;
						}
					}
				else if(Interactive) {
					currentparameters.capture = p;
					if(trace_capture) BPPrintMessage(1,odInfo,"👉 Found CaptureSource = %d\n",p);
					CapturePtr = CreateCaptureFile(CapturePtr);
					}
				else BPPrintMessage(1,odError,"=> _capture(%d) will be ignored because there is no input\n",p);
				break;
			case T11:	// Velocity assignment _vel()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				startvel = FindValue(m,p,currentparameters.currchan);
				if(startvel == Infpos) goto ENDDIAGRAM;
				currentparameters.currvel = startvel;
				if(p > 127) // Velocity is assigned by controller Kx
					velcontrol = currentparameters.velcontrol = p - 128;
				else velcontrol = currentparameters.velcontrol = -1;
				if(SetVariation(m,p_deftcurrentparameters,&currentparameters,p_contparameters,level,-1,id,
						*pp_buff,speed,scale,&endvel,&mapendvalue,&maxbeatsvel,h_table) != OK)
					goto ENDDIAGRAM;
				ibeatsvel = 0.;
				if(maxbeatsvel == 0. || currentparameters.velmode == FIXMAPMODE) {
					maxbeatsvel = 1.; velincrement = 0.;
					}
				else velincrement = endvel - startvel;
				break;
			case T20:	// Articulation assignment _legato() or _staccato()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				startarticul = FindValue(m,p,currentparameters.currchan);
				if(startarticul == Infpos) goto ENDDIAGRAM;
				currentparameters.currarticul = startarticul;
				if(SetVariation(m,p_deftcurrentparameters,&currentparameters,p_contparameters,level,-1,id,*pp_buff,
						speed,scale,&endarticul,&mapendvalue,&maxbeatsarticul,h_table) != OK)
					goto ENDDIAGRAM;
				ibeatsarticul = 0;
				if(maxbeatsarticul == 0 || currentparameters.articulmode == FIXMAPMODE) {
					maxbeatsarticul = 1; articulincrement = 0;
					}
				else articulincrement = endarticul - startarticul;
				break;
			case T13:	// Scriptline assignment
		//		if(level >= Maxlevel) goto NEXTTOKEN;
		//		if(nseq >= Maxconc) goto NEXTTOKEN;
				if((tag=(p_list**) GiveSpace(sizeof(p_list))) == NULL) goto ENDDIAGRAM;
				(**tag).x = p; (**tag).p = NULL;
				if((*p_scriptlist)[nseq] == NULL) (*p_scriptlist)[nseq] = tag;
				else {
					ptag = (*p_scriptlist)[nseq];
					while((**ptag).p != NULL) {
						ptag = (**ptag).p;
						}
					(**ptag).p = tag;
					}
				break;
			case T37:	// Key map assignment _keymap()
	//			if(level >= Maxlevel) goto NEXTTOKEN;
				startmap.p1 = p % 128;
				startmap.q1 = (p - (p % 128)) / 128;
				if(startmap.p1 == Infpos) goto ENDDIAGRAM;
				id += 2;
				m = (tokenbyte) (**pp_buff)[id];
				p = (tokenbyte) (**pp_buff)[id+1];
				startmap.p2 = p % 128;
				startmap.q2 = (p - (p % 128)) / 128;
				currentparameters.map0 = startmap;
				if(currentparameters.mapmode == OFF) currentparameters.mapmode = FIXMAPMODE;
				if(SetVariation(T37,p_deftcurrentparameters,&currentparameters,p_contparameters,level,-1,id,*pp_buff,
						speed,scale,&endval,&mapendvalue,&maxbeatsmap,h_table) != OK)
					goto ENDDIAGRAM;
				ibeatsmap = 0;
				if(maxbeatsmap == 0 || currentparameters.mapmode == FIXMAPMODE) {
					maxbeatsmap = 1;
					mapincrement.p1 = mapincrement.q1 = mapincrement.p2 = mapincrement.q2 = 0;
					if(startmap.p1 == startmap.q1 && startmap.p2 == startmap.q2) {
						currentparameters.mapmode = OFF;
						startmap.p1 = startmap.q1 = 0;
						startmap.p2 = startmap.q2 = 127;
						}
					}
				else {
					mapincrement.p1 = mapendvalue.p1 - startmap.p1;
					mapincrement.q1 = mapendvalue.q1 - startmap.q1;
					mapincrement.p2 = mapendvalue.p2 - startmap.p2;
					mapincrement.q2 = mapendvalue.q2 - startmap.q2;
					}
				break;
			case T38:	// Random velocity assignment _rndvel()
				currentparameters.rndvel = p;
				break;
			case T17:	// _switchon()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				v = p % 128;
				if(v < 64 || v > 69)  {
					BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). v < 64 || v > 69");
					goto ENDDIAGRAM;
					}
				ch = ((p - v) / 128) - 1;
				if(ch < 0 || ch > 15) {
					BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). ch < 0 || ch > 15");
					goto ENDDIAGRAM;
					}
				currswitchstate[ch] = currswitchstate[ch] | (1L << (v - 64));
				newswitch = TRUE;
				break;
			case T18:	// _switchoff()
		//		if(level >= Maxlevel) goto NEXTTOKEN;
				v = p % 128;
				if(v < 64 || v > 69)  {
					BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). v < 64 || v > 69");
					goto ENDDIAGRAM;
					}
				ch = ((p - v) / 128) - 1;
				if(ch < 0 || ch > 15) {
					BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). ch < 0 || ch > 15");
					goto ENDDIAGRAM;
					}
				currswitchstate[ch] = currswitchstate[ch] & ~(1L << (v - 64));
				newswitch = TRUE;
				break;
			default:
				oldp = -1;
			}
	NEXTTOKEN:
		id = id;
		}
	if((result=stop(0,"FillPhaseDiagram")) != OK) return(result);

	// Mark exact ends of sequences and item

	imax = ZERO;
	for(nseq=nseqmem=0; nseq <= (*p_nmax); nseq++) {
		k = PhaseCell(p_Seq,nseq,(*p_maxcol)[nseq]);
		j = (*p_Instance)[k].object;
		if(trace_diagram) BPPrintMessage(1,odInfo,"@@ nseq = %ld maxcol[nseq] = %ld, k = %d, j = %d\n",nseq,(*p_maxcol)[nseq],k,j);
		if(j > 0 || (j == 0 && k == 0))
		// Fixed 2024-09-18 for out-time objects in -gr.koto3 and time-patterns in -gr.tryTimePatterns
			(*p_maxcol)[nseq]++;
		ip = (*p_maxcol)[nseq];
		if(trace_diagram) BPPrintMessage(1,odInfo,"@@@ nseq = %ld, ip = %ld\n",nseq,ip);
		oldnseq = nseq;
		if(Plot(INTIME,&nseqplot,&iplot,&overstrike,FALSE,p_nmax,p_maxcol,p_im,p_Seq,&nseq,maxseqapprox,ip,1) != OK) goto ENDDIAGRAM;
		// This shortens objects that would be too long because of roundings when Kpress > 1
		// Note than an object that was just at the end (in too fast tempo) hasn't been overstriken
		nseq = oldnseq; // nseq might have been changed by Plot() // Added by BB 2021-03-22
		if((*p_maxcol)[nseq] > imax) {
			imax = (*p_maxcol)[nseq];
			nseqmem = nseq;
			}
		}

	LOOKATEND:
	k = PhaseCell(p_Seq,nseqmem,imax);
	if(k < 0 || k > kobj) {
		BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). k < 0 || k > kobj");
		k = 0;
		}
	j = (*p_Instance)[k].object;
	if(trace_diagram || trace_toofast) BPPrintMessage(1,odInfo,"LOOKATEND nseqmem = %ld imax = %ld k = %d j = %d\n",nseqmem,imax,k,j);
	if(j < 0) {
		// Oops! we are outside the table
		BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). LOOKATEND: j < 0");
		imax--;
		if(imax > ZERO) goto LOOKATEND;
		}

	CorrectionFactor = 1.; ErrorDuration = 0;

	if(imax > 0.) {
		if(imax > 1.) {
			// 2026-12-13 Since Class() numbers columns from 0 (2025-10-26), imax columns with Kpress > 1 cover Kpress * imax time units,
			// so dividing by Kpress * (imax - 1) stretched every item by imax/(imax - 1) - fixed by Claude
			if(Kpress >= 2.) CorrectionFactor = (((Ratio * Pduration) / Qduration) / (Kpress * imax));
			else CorrectionFactor = (((Ratio * Pduration) / Qduration) / (imax - 1.));
		// This compensates errors due to overflow in calculating Prod and Ratio
			if(CorrectionFactor < 0.9 || CorrectionFactor > 1.1) {
				if(Create_set) {
					ErrorDuration++;
					BPPrintMessage(1,odError,"Correction factor = %.3f (imax = %ld nseqmem = %ld  nseqmax = %ld)\n",CorrectionFactor,(long)imax,(long)nseqmem,(long)(*p_nmax));
					BPPrintMessage(1,odError,"➡ We will not use chunk or sample #%d\n",Chunk_number);
					}
				else {
					BPPrintMessage(1,odError,"=> Correction factor = %.3f (imax = %ld nseqmem = %ld  nseqmax = %ld)\n",CorrectionFactor,(long)imax,(long)nseqmem,(long)(*p_nmax));
					BPPrintMessage(1,odError,"➡ Possible error of duration");
					if(!PlayChunks) BPPrintMessage(1,odError,"\n\n");
					else BPPrintMessage(1,odError," in chunk #%d\n",Chunk_number);
					}
				}
			else if(!PlayChunks && !Improvize && CorrectionFactor != 1.0) BPPrintMessage(1,odInfo,"Correction of the duration = %.3f: no problem\n",CorrectionFactor);
			}
		if(trace_diagram || trace_toofast) {
			BPPrintMessage(1,odInfo,"Correction factor = %.3f Ratio = %.0f Pduration = %ld Qduration = %ld Kpress = %ld imax = %ld\n",(float)CorrectionFactor,(float)Ratio,(long)Pduration,(long)Qduration,(long)Kpress,(long)imax);
			}
		if(number_skipped > 0) { // Added by BB 2021-02-01
			suggested_quantization = (int)(Quantization * (tempomax + 1) / max_tempo_in_skipped_object * CorrectionFactor);
			if(suggested_quantization > 10)
				suggested_quantization = suggested_quantization - modulo(suggested_quantization,((int)Time_res / 2));
			BPPrintMessage(1,odError,"=> %d objects/notes have been skipped. Quantization should be less than %d ms to avoid it\n",number_skipped,suggested_quantization);
			}
		// Let's put an out-time silence at the end of the item, and attach to it the ultimate control parameter values
		nseq = Minconc;
		ip = imax;
		kobj++;
		(*p_numberobjects) = kobj;
		if(kobj >= MaxObjects) {
			BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). kobj (%ld) >= MaxObjects (%ld). (1)\n",kobj,MaxObjects);
			kobj--; (*p_numberobjects) = kobj;
			goto LASTOBJECTDONE;
			}
		(*p_Instance)[kobj].object = -1;
		if(AttachObjectLists(kobj,nseq,p_waitlist,p_scriptlist,&newswitch,currswitchstate)
			== ABORT) goto ENDDIAGRAM;
		if(Plot(BORDERLINE,&nseqplot,&ip,&overstrike,TRUE,p_nmax,p_maxcol,p_im,p_Seq,&nseq,
			maxseqapprox,ip,kobj) != OK) goto ENDDIAGRAM;
		(*p_maxcol)[nseq]++;
		if(!overstrike && (result=SetObjectParams(FALSE,-1,Minconc,kobj,1,&currentparameters,
				p_contparameters,h_table)) != OK) goto ENDDIAGRAM;
		}


	// Complete last column of diagram

	LASTOBJECTDONE:
	(*p_maxseq) = ZERO;

	for(nseq=0; nseq <= (*p_nmax); nseq++) {
		if((*p_maxcol)[nseq] < 1L) (*p_maxcol)[nseq] = 1L;
		ip = (*p_maxcol)[nseq];
		if((*p_waitlist)[nseq] != NULL || (*p_scriptlist)[nseq] != NULL || newswitch) {
			// Append <<->>
			kobj++; (*p_numberobjects) = kobj;
			if(kobj >= MaxObjects) {
				BPPrintMessage(1,odError,"=> Err. FillPhaseDiagram(). kobj (%ld) >= MaxObjects (%ld). (2)\n",kobj,MaxObjects);
				failed = TRUE; goto ENDDIAGRAM;
				}
			(*p_Instance)[kobj].object = -1;
			if(AttachObjectLists(kobj,nseq,p_waitlist,p_scriptlist,&newswitch,currswitchstate)
				== ABORT) goto ENDDIAGRAM;
			newswitch = FALSE;
			nseqmem = nseq;
			if(Plot(ANYWHERE,&nseqplot,&ip,&overstrike,TRUE,p_nmax,p_maxcol,p_im,p_Seq,
				&nseq,maxseqapprox,ip,kobj)!= OK) goto ENDDIAGRAM;
			if(!overstrike && (result=SetObjectParams(FALSE,-1,nseq,kobj,1,&currentparameters,
				p_contparameters,h_table)) != OK) goto ENDDIAGRAM;
			nseq = nseqmem;
			}
		// BPPrintMessage(1,odInfo,"@@ nseq = %d, ip = %ld, (*p_maxseq) = %ld\n",nseq,(long) ip,(long)(*p_maxseq));
		k = PhaseCell(p_Seq,nseq,ip);
		if(k > 1) (*p_maxcol)[nseq]++;
		(*p_imaxseq)[nseq] = ip = (*p_maxcol)[nseq];
		if(ip > (*p_maxseq)) (*p_maxseq) = ip;
		
		// Mark the end of the sequence
		if(Plot(INTIME,&nseqplot,&ip,&overstrike,TRUE,p_nmax,p_maxcol,p_im,p_Seq,
			&nseq,maxseqapprox,ip,-1) != OK) goto ENDDIAGRAM;
		rest = FALSE;
	//	for(iseq=1L; iseq <= (*p_imaxseq)[nseq]; iseq++) { Fixed by BB 2021-03-20
		for(iseq=ZERO; iseq <= (*p_imaxseq)[nseq]; iseq++) {
			k = PhaseCell(p_Seq,nseq,iseq);
			if(k == 0) continue;
			if(k == 1) {
				if(rest == FALSE && nseq < Minconc) rest = TRUE;
				else {	// Replace trailing silences with empty objects
					if(iseq > 1L && PhaseCellSet(p_Seq,nseq,iseq,0) != OK) goto ENDDIAGRAM;
					}
				}
			else rest = FALSE;
			}
		}
		
	failed = FALSE;

	if(show_diagram) {
		BPPrintMessage(1,odInfo,"\n");
		ShowPhaseDiagram((*p_nmax),(*p_imaxseq));
		BPPrintMessage(1,odInfo,"\n");
		}

	ENDDIAGRAM:

	// if(ShowMessages || MaxObjects > 500) HideWindow(Window[wInfo]); 2024-09-11

	for(i=0; i < MAXSTRINGCONSTANTS; i++) {
		h = (Handle)(*h_table)[i].point;
		MyDisposeHandle(&h);
		}
	MyDisposeHandle((Handle*)&h_table);
	DisposeSavedChannelParameters();
	MyDisposeHandle((Handle*)&p_origin);
	MyDisposeHandle((Handle*)&p_waitlist);
	MyDisposeHandle((Handle*)&p_scriptlist);
	MyDisposeHandle((Handle*)&p_im);
	MyDisposeHandle((Handle*)&p_maxcol);
	MyDisposeHandle((Handle*)&p_objectsfound);
	MyDisposeHandle((Handle*)&p_seq);
	MyDisposeHandle((Handle*)&p_deftnseq);
	MyDisposeHandle((Handle*)&p_currobject);

	MyDisposeHandle((Handle*)&p_deftcurrentparameters);

	MyDisposeHandle((Handle*)&p_deftvelincrement);
	MyDisposeHandle((Handle*)&p_deftstartvel);
	MyDisposeHandle((Handle*)&p_deftrndvel);
	MyDisposeHandle((Handle*)&p_deftvelcontrol);
	MyDisposeHandle((Handle*)&p_deftibeatsvel);
	MyDisposeHandle((Handle*)&p_deftmaxbeatsvel);

	MyDisposeHandle((Handle*)&p_deftarticulincrement);
	MyDisposeHandle((Handle*)&p_deftstartarticul);
	MyDisposeHandle((Handle*)&p_deftibeatsarticul);
	MyDisposeHandle((Handle*)&p_deftmaxbeatsarticul);

	MyDisposeHandle((Handle*)&p_deftmapincrement);
	MyDisposeHandle((Handle*)&p_deftstartmap);
	MyDisposeHandle((Handle*)&p_deftibeatsmap);
	MyDisposeHandle((Handle*)&p_deftmaxbeatsmap);

	MyDisposeHandle((Handle*)&p_defttransposeincrement);
	MyDisposeHandle((Handle*)&p_deftstarttranspose);
	MyDisposeHandle((Handle*)&p_deftibeatstranspose);
	MyDisposeHandle((Handle*)&p_deftmaxbeatstranspose);

	MyDisposeHandle((Handle*)&p_deftxpandval);
	MyDisposeHandle((Handle*)&p_deftxpandkey);

	for(level=0; level < (MyGetHandleSize((Handle)p_deftcontparameters) / sizeof(ContParameters));
			level++) {
		h = (Handle)(*p_deftcontparameters)[level].values;
		MyDisposeHandle(&h);
		}
	MyDisposeHandle((Handle*)&p_deftcontparameters);

	for(level=0; level < (MyGetHandleSize((Handle)p_contparameters) / sizeof(ContParameters)); level++) {
		h = (Handle)(*p_contparameters)[level].values;
		MyDisposeHandle(&h);
		}
	MyDisposeHandle((Handle*)&p_contparameters);

	if(failed) { // 2026-11-08 'result' may still be OK after an error, and the caller would then use an undefined maxseq and an undersized p_T - fixed by Claude
		if(result == OK) result = MISSED;
		return(result);
		}

	(*p_maxseq)++; // Now we got the exact value.
	MaxObjects = (*p_numberobjects) + 1; 	// Now we got the exact value.

	if(MaxObjects > 5000) (*p_bigitem) = TRUE;

	// Sizing down handles to save space

	MySetHandleSize((Handle*)&p_Instance,(Size)MaxObjects * sizeof(SoundObjectInstanceParameters));
	MySetHandleSize((Handle*)&p_ObjectSpecs,(Size)MaxObjects * sizeof(objectspecs**));
	MySetHandleSize((Handle*)&p_Articul,(Size)MaxObjects * sizeof(short));
	MySetHandleSize((Handle*)&p_T,(Size) (*p_maxseq+2) * sizeof(Milliseconds));

	if((result=stop(0,"FillPhaseDiagram")) != OK) return(result);

	/* if(!foundobject && ShowGraphic && !ShowObjectGraph && !ShowPianoRoll && !ScriptExecOn && Jbol < 3
			&& Jpatt == 0 && ((*p_numberobjects) > 30) && !ToldAboutPianoRoll) {
		ToldAboutPianoRoll = TRUE;
		ShowPianoRoll = TRUE;
		BPPrintMessage(0,odInfo,"This project doesn't require sound-objects. We'll use piano roll display\n");
		} */

	/* if(ShowGraphic && !ShowObjectGraph && !ShowPianoRoll)
		ShowObjectGraph = TRUE; */
		
	if(trace_diagram || trace_toofast) BPPrintMessage(1,odInfo, "Finished filling phase diagram\n");
	return(OK);
	}

int Plot(char where,int *p_nseqplot,unsigned long *p_iplot,char *p_overstrike,int force,
	int *p_nmax,unsigned long **p_maxcol,double **p_im,
	long ****p_seq,int *p_nseq,double maxseq,unsigned long iplot,int newk) {
	int oldk,gotnewline,nseq;
	(*p_overstrike) = FALSE;
	switch(where) {
		case INTIME: // Normal mode
			oldk = PhaseCell(p_seq,*p_nseq,iplot);
			if(!force && oldk > 1) {
				// This may happen due to roundings after arithmetic overflows
			//	BPPrintMessage(1,odInfo,"Plot(2) PLOTOUTSIDE nseq = %d, iplot = %ld, oldk = %d, newk = %d\n",*p_nseq,(long)iplot, oldk, newk);
				goto PLOTOUTSIDE;
				}
			if(force && oldk > 1 && newk > 1) {
				// When newk == 1 with force, table contains arbitrary numbers, so oldk is irrelevant
				BPPrintMessage(1,odError,"=> Error Plot(): overwrote object #%d\n",oldk);
				(*p_Instance)[oldk].object = 0;
				}
			if(trace_toofast && oldk >= 0) BPPrintMessage(1,odInfo,"Plot() INTIME nseq = %d, iplot = %ld, oldk = %d, newk = %d\n",(*p_nseq),(long)iplot,oldk,newk);
			if(PhaseCellSet(p_seq,*p_nseq,iplot,newk) != OK) return(ABORT);
			(*p_nseqplot) = (*p_nseq); // 2025-01-14
			if(newk >= 1) {
				if(newk >= MaxObjects) {
					BPPrintMessage(1,odError,"=> Err. Plot(): newk (%d) >= MaxObjects (%ld)\n",newk, MaxObjects); // 2026-04-30
					}
				(*p_Instance)[newk].nseq = (*p_nseq); // 2025-01-15
				}
			break;
		case OUTTIME: // Out-time object or simple note
	PLOTOUTSIDE:
			if(iplot > (*p_iplot)) {
				(*p_iplot) = iplot;
				(*p_nseqplot) = Minconc + 1;
				}
			if(newk == 0 || newk == 1) {
	//			(*p_overstrike) = TRUE;
				if(trace_toofast) BPPrintMessage(1,odInfo,"@@@ newk = %d\n",newk);
				return(OK);
				}
			if(trace_toofast) BPPrintMessage(1,odInfo,"Plot(4) PLOTOUTSIDE nseqplot = %d, iplot = %ld, oldk = %d, newk = %d\n",(*p_nseqplot),(long)iplot,oldk,newk);
			if((*p_nseqplot) >= Maxconc) {
				NEWCOLUMN:
							(*p_nseqplot) = Minconc + 1;
							(*p_iplot)++;
				}
			if((*p_iplot) >= maxseq || (Quantization > 0 && (((*p_iplot) - iplot) > (200L / Quantization)) && !force)) {
				(*p_overstrike) = TRUE;
				if(trace_overstrike) BPPrintMessage(1,odError,"=> overstrike1 (*p_iplot) = %ld maxseq = %ld iplot = %ld force = %d\n",(long)(*p_iplot),(long)maxseq,(long)iplot,(int)force);
				TellSkipped();
				return(OK);
				}
			if((*p_nseqplot) > (*p_nmax)) {
				if(trace_toofast) BPPrintMessage(1,odInfo,"MakeNewLineInPhaseTable(1)\n");
				if((gotnewline=MakeNewLineInPhaseTable((*p_nseqplot),p_nmax,p_im,maxseq,
						p_maxcol)) != OK) {
					if(gotnewline == ABORT) return(ABORT);
					goto NEWCOLUMN;
					}
				}
			oldk = PhaseCell(p_seq,*p_nseqplot,*p_iplot);
			if(PhaseCellSet(p_seq,*p_nseqplot,*p_iplot,newk) != OK) return(ABORT);
			if(newk >= 1) (*p_Instance)[newk].nseq = (*p_nseqplot); // 2025-01-15
			if((*p_iplot) > (*p_maxcol)[*p_nseqplot]) {
				if(trace_toofast) BPPrintMessage(1,odInfo,"@ iplot = %ld\n",(*p_iplot));
				(*p_maxcol)[*p_nseqplot] = (*p_iplot);
				}
			(*p_nseqplot)++;
			break;
		case ANYWHERE: // Append <<->> anywhere on the phase diagram
			if(newk == 0 || newk == 1) {
				return(OK);
				}
			for(nseq=0; nseq < Maxconc; nseq++) {
				if(nseq > (*p_nmax)) {
					if((*p_ObjectSpecs)[newk] == NULL && ObjScriptLine(newk) == NULL) {
						(*p_overstrike) = TRUE;
						if(trace_overstrike) BPPrintMessage(1,odError,"overstrike2 nseq = %ld\n",(long)nseq);
						return(OK);
						}
					if(trace_toofast) BPPrintMessage(1,odInfo,"MakeNewLineInPhaseTable(2)\n");
					if((gotnewline=MakeNewLineInPhaseTable(nseq,p_nmax,p_im,maxseq,p_maxcol))
							!= OK) {
						if(gotnewline == ABORT) return(ABORT);
						force = TRUE;
						goto NEWCOLUMN;
						}
					}
				oldk = PhaseCell(p_seq,nseq,iplot);
				if(oldk > 1 || oldk == -1) continue;
				if(PhaseCellSet(p_seq,nseq,iplot,newk) != OK) return(ABORT);
				(*p_nseq) = nseq;
				if(newk >= 1) (*p_Instance)[newk].nseq = nseq; // 2025-01-15
				if(iplot > (*p_maxcol)[nseq]) (*p_maxcol)[nseq] = iplot;
				return(OK);
				}
			(*p_overstrike) = TRUE;
			if(trace_overstrike) BPPrintMessage(1,odError,"overstrike3\n");
			break;
		case BORDERLINE: // At the end of the item
			if(newk == 0 || newk == 1) {
	//			(*p_overstrike) = TRUE;
				return(OK);
				}
			nseq = Minconc;
			oldk = PhaseCell(p_seq,nseq,iplot);
			if(oldk > 1) {
				force = TRUE;
				if((*p_ObjectSpecs)[newk] == NULL && ObjScriptLine(newk) == NULL) {
	//				(*p_Instance)[newk].object = 0;
					(*p_overstrike) = TRUE;
					if(trace_overstrike) BPPrintMessage(1,odError,"overstrike4\n");
					return(OK);
					}
				else goto PLOTOUTSIDE;
				}
			if(PhaseCellSet(p_seq,nseq,iplot,newk) != OK) return(ABORT);
			if(newk >= 1) (*p_Instance)[newk].nseq = nseq; // 2025-01-15
			if(iplot > (*p_maxcol)[nseq]) (*p_maxcol)[nseq] = iplot;
			break;
		}
	return(OK);
	}

unsigned long Class(double i) {
	unsigned long result;
	if(i < 0.) {
		// Happens in beginning of table
		return(ZERO);
		}
	if(Kpress < 1.) {
		BPPrintMessage(0,odError,"=> Err. Class(). Kpress < 1.");
		Kpress = 1.;
		}
	if(Kpress < 2.) Kpress = 1.; // 2025-10-26
	// if(Kpress < 2. || i < 1.) return((unsigned long)i);
	// if(Kpress < 2. || i < 0.) return((unsigned long)i); 
	// result = 1L + ((unsigned long)(floor(i) / Kpress));
	// 2026-12-13 A position within a millionth of a column below its boundary is taken as on the boundary: positions are sums of durations,
	// rounded when they are fractional or above 2^53 (Kpress = 1.8e12 in Visser.Waves), and floor() put such objects one column early (10 ms).
	// Kpress being an integer, this changes nothing when Kpress < 1000000 - fixed by Claude
	result = (unsigned long)((floor(i) + Kpress * 1e-6) / Kpress);
	// BPPrintMessage(1,odInfo,"\nClass(%.4f) = %ld, Kpress = %.4f\n",i,result,Kpress);
	return(result);
	}


int FindParameterIndexAndCreateStorage(ContParameters **p_param,int level,int paramnameindex) {
	int i,j,maxnumber;
//	Handle h;
	ContParameterSpecs **ptr;

	if(level >= Maxlevel) {
		BPPrintMessage(1,odError,"=> Err. FindParameterIndexAndCreateStorage(). level >= Maxlevel");
		return(ABORT);
		}
	if((*p_param)[level].values == NULL) {
		if(trace_FindParameterIndex) BPPrintMessage(0,odInfo,"@&@  (*p_param)[%d].values = NULL, paramnameindex = %d, MaxParameters = %d\n",level,paramnameindex,MaxParameters);
		maxnumber = IPANORAMIC + 1 + MaxParameters;
		if((ptr=(ContParameterSpecs**)
			GiveSpace((Size) maxnumber * sizeof(ContParameterSpecs))) == NULL) return(ABORT);
		(*p_param)[level].values = ptr;
		for(j = 0; j < maxnumber; j++) {
			(*((*p_param)[level].values))[j].index = -1;
			(*((*p_param)[level].values))[j].mode = FIXMAPMODE;
			(*((*p_param)[level].values))[j].increment = 0.;
			(*((*p_param)[level].values))[j].maxbeats = 1.;
			(*((*p_param)[level].values))[j].active = FALSE;
			(*((*p_param)[level].values))[j].known = FALSE;
			(*((*p_param)[level].values))[j].fresh = FALSE;
			(*((*p_param)[level].values))[j].control = -1;
			(*((*p_param)[level].values))[j].start
				= (*((*p_param)[level].values))[j].v0
				= (*((*p_param)[level].values))[j].v1
				= 0.;
			(*((*p_param)[level].values))[j].channel = 0;
			(*((*p_param)[level].values))[j].scale = DefaultScaleParam;
			(*((*p_param)[level].values))[j].blockkey = DefaultBlockKey;
			(*((*p_param)[level].values))[j].imax = ZERO;
			(*((*p_param)[level].values))[j].ibeats = 0;
			(*((*p_param)[level].values))[j].point = NULL;
			}
		(*((*p_param)[level].values))[IPITCHBEND].start
			= (*((*p_param)[level].values))[IPITCHBEND].v0
			= (*((*p_param)[level].values))[IPITCHBEND].v1
			= DEFTPITCHBEND;
		(*((*p_param)[level].values))[IVOLUME].start
			= (*((*p_param)[level].values))[IVOLUME].v0
			= (*((*p_param)[level].values))[IVOLUME].v1
			= DeftVolume;
		(*((*p_param)[level].values))[IPANORAMIC].start
			= (*((*p_param)[level].values))[IPANORAMIC].v0
			= (*((*p_param)[level].values))[IPANORAMIC].v1
			= DeftPanoramic;
		(*((*p_param)[level].values))[IPRESSURE].start
			= (*((*p_param)[level].values))[IPRESSURE].v0
			= (*((*p_param)[level].values))[IPRESSURE].v1
			= DEFTPRESSURE;
		(*((*p_param)[level].values))[IMODULATION].start
			= (*((*p_param)[level].values))[IMODULATION].v0
			= (*((*p_param)[level].values))[IMODULATION].v1
			= DEFTMODULATION;
		
		(*((*p_param)[level].values))[IVOLUME].index = IVOLUME;
		(*((*p_param)[level].values))[IPITCHBEND].index = IPITCHBEND;
		(*((*p_param)[level].values))[IPANORAMIC].index = IPANORAMIC;
		(*((*p_param)[level].values))[IPRESSURE].index = IPRESSURE;
		(*((*p_param)[level].values))[IMODULATION].index = IMODULATION;
		(*p_param)[level].number = IPANORAMIC + 1;
		}		
	if(paramnameindex < 0) {
		if(trace_FindParameterIndex) BPPrintMessage(0,odInfo,"@&@ paramnameindex = %d\n",paramnameindex);
		return(-1);
		}
	// 2026-11-08 The names "pitchbend", "volume", "modulation", "pressure" and "panoramic" are string constants
	// IPITCHBEND..IPANORAMIC (see FixStringConstant()), stored at the same index. ParamNameIndexToParameter[] is only set
	// for additional parameters of Csound instruments, so it returned -1 for them, and e.g. _cont(volume) or
	// _cont(pitchbend) were ignored - fixed by Claude
	if(paramnameindex <= IPANORAMIC) return(paramnameindex);
	i = ParamNameIndexToParameter[paramnameindex];
	return(i);

	/// DELETE BELOW
/*	maxnumber = MyGetHandleSize((Handle)(*p_param)[level].values) / sizeof(ContParameterSpecs);
	if(trace_FindParameterIndex) BPPrintMessage(0,odInfo,"@&@ maxnumber = %d\n",maxnumber);

	for(i = 0; i < maxnumber; i++) {
		if(paramnameindex >= 0 && (*((*p_param)[level].values))[i].index == paramnameindex) {
			if(FALSE && trace_FindParameterIndex) BPPrintMessage(0,odInfo,"@&@ Found1 paramnameindex (%d) « %s » for i = %d, level = %d\n",paramnameindex,*((*p_StringConstant)[paramnameindex]),i,level);
		//	return(i); // 2026-10-20
			break;
			}
		if((*((*p_param)[level].values))[i].index == -1) {
			(*((*p_param)[level].values))[i].index = paramnameindex;
			if(FALSE && trace_FindParameterIndex) BPPrintMessage(0,odInfo,"@&@ Found2 paramnameindex (%d) « %s » for i = %d, level = %d\n",paramnameindex,*((*p_StringConstant)[paramnameindex]),i,level);
		//	return(i); // 2026-10-26
			break;
			}
		}
	if(FALSE && trace_FindParameterIndex) BPPrintMessage(0,odInfo,"@&@ Found3 paramnameindex (%d) « %s » for i = %d, level = %d\n",paramnameindex,*((*p_StringConstant)[paramnameindex]),i,level);
	if(i >= maxnumber) {
		if(trace_FindParameterIndex) BPPrintMessage(0,odInfo,"@&@ i(%d) >= maxnumber(%d)\n",i,maxnumber);
		h = (Handle) ((*p_param)[level].values);
		MySetHandleSize(&h,(Size)(i+1) * sizeof(ContParameterSpecs)); // 2026-10-19 it was (i+2)
		(*p_param)[level].values = (ContParameterSpecs**) h;
		(*((*p_param)[level].values))[i].index = paramnameindex;
		maxnumber2 = MyGetHandleSize(h) / sizeof(ContParameterSpecs);
		for(j = i; j < maxnumber2; j++) { // 2026-10-21 it was j = (i + 1)
			if(trace_FindParameterIndex) BPPrintMessage(0,odInfo,"+ j = %d\n",j);
			if(j > i) (*((*p_param)[level].values))[j].index = -1;
			(*((*p_param)[level].values))[j].mode = FIXMAPMODE;
			(*((*p_param)[level].values))[j].increment = 0.;
			(*((*p_param)[level].values))[j].maxbeats = 1.;
			(*((*p_param)[level].values))[j].active = FALSE;
			(*((*p_param)[level].values))[j].known = FALSE;
			(*((*p_param)[level].values))[j].fresh = FALSE;
			(*((*p_param)[level].values))[j].start
				= (*((*p_param)[level].values))[j].v0
				= (*((*p_param)[level].values))[j].v1
				= 0.;
			(*((*p_param)[level].values))[j].channel = 0;
			(*((*p_param)[level].values))[j].scale = DefaultScaleParam;
			(*((*p_param)[level].values))[j].blockkey = DefaultBlockKey;
			(*((*p_param)[level].values))[j].imax = ZERO;
			(*((*p_param)[level].values))[j].ibeats = 0;
			(*((*p_param)[level].values))[j].point = NULL;
			}
		if(!DoneSpecial && i > (IPANORAMIC + 1)) {
			if(trace_done_special) BPPrintMessage(0,odInfo,"=> @&@ !DoneSpecial, i = %d, (*p_param)[%d].number = %d, paramnameindex = %d\n",i,level,(*p_param)[level].number,paramnameindex);
			i--;
			(*((*p_param)[level].values))[i].index = paramnameindex;
			(*((*p_param)[level].values))[i].mode = CONTINUOUS;
			(*((*p_param)[level].values))[i].increment = 0.;
			(*((*p_param)[level].values))[i].maxbeats = 1.;
			(*((*p_param)[level].values))[i].active = FALSE;
			(*((*p_param)[level].values))[i].known = FALSE;
			(*((*p_param)[level].values))[i].fresh = FALSE;
			(*((*p_param)[level].values))[i].start
				= (*((*p_param)[level].values))[i].v0
				= (*((*p_param)[level].values))[i].v1
				= 0.;
			(*((*p_param)[level].values))[i].channel = 0;
			(*((*p_param)[level].values))[i].scale = DefaultScaleParam;
			(*((*p_param)[level].values))[i].blockkey = DefaultBlockKey;
			(*((*p_param)[level].values))[i].imax = ZERO;
			(*((*p_param)[level].values))[i].ibeats = 0;
			(*((*p_param)[level].values))[i].point = NULL;
			}
		}
	(*p_param)[level].number = i + 1;
	DoneSpecial = TRUE;
	i = ParamNameIndexToParameter[paramnameindex];
	return(i); */
	}


double BeatsTolerance(double maxbeats) {
	// 2026-12-13 ibeats and maxbeats are stored as float: sums of fractional beats differ from maxbeats by its precision - by Claude
	return(fabs(maxbeats) * 1e-5);
	}


int UpdateParameter(int i,ContParameters **p_contparameters,int level,double duration) {
	// 2026-12-13 Beats and duration are doubles: they were truncated to integers, while they are fractional when Prod is not a multiple
	// of the tempo (e.g. after the compression step changed Ratio), and v0, v1 are kept between the start and end values of the
	// variation instead of being extrapolated beyond it - fixed by Claude
	int imax;
	double start,ibeats,maxbeats,a0,a1;

	if(level >= Maxlevel) {
		BPPrintMessage(0,odError,"=> Err. UpdateParameter(). level >= Maxlevel");
		return(OK);
		}
	if((*p_contparameters)[level].values == NULL) {
		BPPrintMessage(0,odError,"=> Err. UpdateParameter(). (*p_contparameters)[level].values == NULL");
		return(OK);
		}
	if(i < 0) {
		BPPrintMessage(0,odError,"=> Err. UpdateParameter(). i < 0");
		return(OK);
		}
	imax = MyGetHandleSize((Handle)((*p_contparameters)[level].values)) / sizeof(ContParameterSpecs);
	if(i < 0 || i >= imax) {
		BPPrintMessage(0,odError,"=> Err. UpdateParameter(). i < 0 || i >= imax");
		return(ABORT);
		}

	start = (*((*p_contparameters)[level].values))[i].start;

	if(trace_parameters) BPPrintMessage(1,odInfo,"contparameter #%d level = %d active = %d start = %.3f\n",i,level,(*((*p_contparameters)[level].values))[i].active,(*((*p_contparameters)[level].values))[i].start);

	if((*((*p_contparameters)[level].values))[i].active) {
		ibeats = (*((*p_contparameters)[level].values))[i].ibeats;
		maxbeats = (*((*p_contparameters)[level].values))[i].maxbeats;
		if(trace_parameters)
			BPPrintMessage(1,odInfo,"UpdateParameter(%d) start = %.2f, ibeats = %.2f maxbeats = %.2f duration = %.2f, increment = %.2f\n",i,start,ibeats,maxbeats,duration,(((*((*p_contparameters)[level].values))[i].increment)));
		if((*((*p_contparameters)[level].values))[i].point != NULL
				&& (ibeats + duration) > maxbeats + BeatsTolerance(maxbeats)) {
			BPPrintMessage(0,odError,"=> Err. UpdateParameter(). ibeats(%.2f) + duration(%.2f) > maxbeats(%.2f), i = %d\n",ibeats,duration,maxbeats,i);
			(*((*p_contparameters)[level].values))[i].active = FALSE;
			return(OK);
			}
		if(maxbeats > 0.) {
			a0 = ibeats / maxbeats;
			a1 = (ibeats + duration) / maxbeats;
			}
		else a0 = a1 = 1.;
		if(a0 > 1.) a0 = 1.;
		if(a1 > 1.) a1 = 1.;
		(*((*p_contparameters)[level].values))[i].v0
			= start + ((*((*p_contparameters)[level].values))[i].increment * a0);
		(*((*p_contparameters)[level].values))[i].v1
			= start + ((*((*p_contparameters)[level].values))[i].increment * a1);
		//  If the variation is tabulated, this v1 may be wrong when (ibeats + duration) > maxbeats, but it will later be set properly by SetObjectParam() using the last value in the table...
		if(trace_parameters) BPPrintMessage(1,odInfo,"-> v0 = %.2f, v1 = %.2f\n",(*((*p_contparameters)[level].values))[i].v0,(*((*p_contparameters)[level].values))[i].v1);
		}
	else
		(*((*p_contparameters)[level].values))[i].v0
			= (*((*p_contparameters)[level].values))[i].v1 = start;
	(*((*p_contparameters)[level].values))[i].scale = DefaultScaleParam;
	(*((*p_contparameters)[level].values))[i].blockkey = DefaultBlockKey;
	return(OK);
	}


int IncrementParameter(int i,ContParameters **p_contparameters,int level,double addbeats) {
	int imax;
	double ibeats;	// 2026-12-13 Was 'unsigned long': with fractional beats the sum never reached maxbeats, so the variation went on after
	// its end value and the next objects got extrapolated values (pressure 254 sent as a data byte of 253, which shifted all following
	// events of ShapesInRhythm.mid by 2048 s) - fixed by Claude

	if((*p_contparameters)[level].values == NULL) {
		BPPrintMessage(0,odError,"=> Err. IncrementParameter(). (*p_contparameters)[level].values == NULL");
		return(ABORT);
		}
	imax = MyGetHandleSize((Handle)((*p_contparameters)[level].values)) / sizeof(ContParameterSpecs);
	if(i < 0 || i >= imax) {
		BPPrintMessage(0,odError,"=> Err. IncrementParameter(). i < 0 || i >= imax");
		return(ABORT);
		}
	if(level >= Maxlevel) return(ABORT);

	// 2026-11-08: saved variations of other channels go on counting beats, even if the current one is not active - fixed by Claude
	if(i <= IPANORAMIC && p_SavedChanValid != NULL && level >= 0 && level < SavedChanLevels) {
		int chan;
		long is;
		ContParameterSpecs *s;
		for(chan = 1; chan <= MAXCHAN; chan++) {
			is = SAVEDCHANINDEX(level,chan,i);
			if(!(*p_SavedChanValid)[is]) continue;
			s = &((*p_SavedChanParam)[is]);
			if(!s->active) continue;
			s->ibeats += addbeats;
			if(s->ibeats + BeatsTolerance(s->maxbeats) >= s->maxbeats) {	// The variation is over: keep its end value
				s->start = s->start + s->increment;
				s->v0 = s->v1 = s->start;
				s->increment = 0.;
				s->active = FALSE;
				}
			}
		}

	if(!(*((*p_contparameters)[level].values))[i].active) return(OK);

	ibeats = (*((*p_contparameters)[level].values))[i].ibeats + addbeats;
	if(ibeats + BeatsTolerance((*((*p_contparameters)[level].values))[i].maxbeats) >= (*((*p_contparameters)[level].values))[i].maxbeats) {
		(*((*p_contparameters)[level].values))[i].active = FALSE;
		(*((*p_contparameters)[level].values))[i].v1 = (*((*p_contparameters)[level].values))[i].v0;
		(*((*p_contparameters)[level].values))[i].increment = 0.;
		}
	else (*((*p_contparameters)[level].values))[i].ibeats = ibeats;
	return(OK);
	}


long PhaseCell(long ****p_seq,int nseq,unsigned long col) {
	// 2026-12-04 Value of column 'col' of line 'nseq' of the phase diagram: 1 (as in a new line) beyond the columns allocated - by Claude
	long **line;
	line = (*p_seq)[nseq];
	if(line == NULL || col >= (unsigned long)(MyGetHandleSize((Handle) line) / sizeof(long))) return(1L);
	return((*line)[col]);
	}

int PhaseCellSet(long ****p_seq,int nseq,unsigned long col,long value) {
	// 2026-12-04 Set column 'col' of line 'nseq' of the phase diagram, making the line longer if needed: new columns get 1 - by Claude
	long **line;
	unsigned long size,newsize,i;
	line = (*p_seq)[nseq];
	if(line == NULL) {
		BPPrintMessage(0,odError,"=> Err. PhaseCellSet(). Line %d of the phase diagram does not exist\n",nseq);
		return(ABORT);
		}
	size = (unsigned long)(MyGetHandleSize((Handle) line) / sizeof(long));
	if(col >= size) {
		newsize = 2 * size;
		if(newsize < col + 1) newsize = col + 1;
		if(MySetHandleSize((Handle*) &line,(Size) newsize * sizeof(long)) != OK) return(ABORT);
		for(i = size; i < newsize; i++) (*line)[i] = 1L;
		(*p_seq)[nseq] = line;
		}
	(*line)[col] = value;
	return(OK);
	}

int PhaseLineMinSize(long ****p_seq,int nseq,unsigned long newsize) {
	// 2026-12-04 Make line 'nseq' of the phase diagram at least 'newsize' columns long, new columns getting 1 - by Claude
	long **line;
	unsigned long size,i;
	line = (*p_seq)[nseq];
	if(line == NULL) return(OK);
	size = (unsigned long)(MyGetHandleSize((Handle) line) / sizeof(long));
	if(size >= newsize) return(OK);
	if(MySetHandleSize((Handle*) &line,(Size) newsize * sizeof(long)) != OK) return(ABORT);
	for(i = size; i < newsize; i++) (*line)[i] = 1L;
	(*p_seq)[nseq] = line;
	return(OK);
	}

int MakeNewLineInPhaseTable(int nseq,int *p_nmax,double **p_im,double maxseq,
	unsigned long **p_maxcol) {
	long **ptr;
	unsigned long iseq;
	Size size;
	if(nseq >= Maxconc) {
		BPPrintMessage(0,odError,"=> Error MakeNewLineInPhaseTable() nseq >= Maxconc\n");
		BPPrintMessage(1,odInfo,"nseq = %ld, nmax = %d, maxseq = %.0f, Maxconc = %ld\n",(long)nseq,*p_nmax,maxseq,(long)Maxconc);
	//	TellSkipped();
		return(ABORT);
		}
	// 2026-12-04 A line is no longer allocated for all the columns of the item (maxseq + 1): it starts with PHASELINESTART columns
	// and grows when a column beyond its size is written (PhaseCellSet()); columns not allocated read as 1 (PhaseCell()), the value
	// that every column of a new line was given. Lines were allocated for all Maxconc lines, which counts one line per '{', so an
	// imported MusicXML score of 625809 columns took 3124 lines of 5 MB (15.6 GB) although it used 80 of them - fixed by Claude
	size = (Size)(maxseq + 1.);
	if(size > PHASELINESTART) size = PHASELINESTART;
	if(size < 1) size = 1;
	ptr = (long**) GiveSpace(size * sizeof(long));
	if(((*p_Seq)[nseq]=ptr) == NULL) {
		BPPrintMessage(0,odError,"=> Memory size error MakeNewLineInPhaseTable()\n");
		return(ABORT);
		}

	(*p_im)[nseq] = Round(1. - Kpress);
	(*p_maxcol)[nseq] = Class((*p_im)[nseq]);

	if((*p_nmax) < nseq) (*p_nmax) = nseq;

	// BPPrintMessage(0,odError,"MakeNewLineInPhaseTable nseq = %ld, nmax = %ld (*p_im)[nseq] = %.0f (*p_maxcol)[nseq] = %ld\n",(long)nseq,(long)(*p_nmax),(double)(*p_im)[nseq],(long)(*p_maxcol)[nseq]);
	// Formerly Plot(INTIME,...,1) for each column: the same values, and the same side effect on (*p_Instance)[1].nseq
	for(iseq = ZERO; iseq < (unsigned long) size; iseq++) (*ptr)[iseq] = 1;
	(*p_Instance)[1].nseq = nseq;
	return(OK);
	}


int CopyContinuousParameters(ContParameters **p_a,int na,ContParameters **p_b,int nb) {
// Makes a copy of the record except 'imax' and 'point', the pointer to a table
	int i,j;
	long n;

	if(na >= Maxlevel) return(OK);
	if((*p_a)[na].values == NULL) {
		BPPrintMessage(0,odError,"=> Err. CopyContinuousParameters(). (*p_a)[na].values) == NULL");
		return(ABORT);
		}
	for(i = 0; i < (*p_a)[na].number; i++) {
		j = FindParameterIndexAndCreateStorage(p_b,nb,(*((*p_a)[na].values))[i].index);
	//	if(j < 0) return(OK);
		// Creates storage if needed	
		(*((*p_b)[nb].values))[i].index = (*((*p_a)[na].values))[i].index;
		(*((*p_b)[nb].values))[i].channel = (*((*p_a)[na].values))[i].channel;
		(*((*p_b)[nb].values))[i].scale = (*((*p_a)[na].values))[i].scale;
		(*((*p_b)[nb].values))[i].blockkey = (*((*p_a)[na].values))[i].blockkey;
		(*((*p_b)[nb].values))[i].mode = (*((*p_a)[na].values))[i].mode;
		(*((*p_b)[nb].values))[i].active = (*((*p_a)[na].values))[i].active;
		(*((*p_b)[nb].values))[i].known = (*((*p_a)[na].values))[i].known;
		(*((*p_b)[nb].values))[i].fresh = (*((*p_a)[na].values))[i].fresh;
		(*((*p_b)[nb].values))[i].control = (*((*p_a)[na].values))[i].control;
		(*((*p_b)[nb].values))[i].start = (*((*p_a)[na].values))[i].start;
		(*((*p_b)[nb].values))[i].increment = (*((*p_a)[na].values))[i].increment;
		(*((*p_b)[nb].values))[i].ibeats = (*((*p_a)[na].values))[i].ibeats;
		(*((*p_b)[nb].values))[i].maxbeats = (*((*p_a)[na].values))[i].maxbeats;
		(*((*p_b)[nb].values))[i].point = (*((*p_a)[na].values))[i].point;
		(*((*p_b)[nb].values))[i].v0 = (*((*p_a)[na].values))[i].v0;
		(*((*p_b)[nb].values))[i].v1 = (*((*p_a)[na].values))[i].v1;
		}
	// 2026-11-12 The storage of 'nb' may have more slots than 'na' (additional parameters get their slots when an object
	// is met, see SetObjectParams()). These slots kept the values of the previous expression or field at the same level,
	// so that in "{_ins(6) _value(blah,20) E4} {_ins(6) D4}" D4 got 20 and in "{_ins(6) _cont(blah) _value(blah,0) D4
	// _value(blah,50)} {_ins(6) E4}" E4 got 50, whatever its part. They are now reset to "no value" - fixed by Claude
	n = ((*p_b)[nb].values == NULL) ? 0 : MyGetHandleSize((Handle)(*p_b)[nb].values) / sizeof(ContParameterSpecs);
	for(i = (*p_a)[na].number; i < n; i++) {
		(*((*p_b)[nb].values))[i].mode = FIXMAPMODE;
		(*((*p_b)[nb].values))[i].active = FALSE;
		(*((*p_b)[nb].values))[i].known = FALSE;
		(*((*p_b)[nb].values))[i].fresh = FALSE;
		(*((*p_b)[nb].values))[i].control = -1;
		(*((*p_b)[nb].values))[i].start = (*((*p_b)[nb].values))[i].v0 = (*((*p_b)[nb].values))[i].v1 = 0.;
		(*((*p_b)[nb].values))[i].increment = 0.;
		(*((*p_b)[nb].values))[i].ibeats = 0;
		(*((*p_b)[nb].values))[i].maxbeats = 1.;
		(*((*p_b)[nb].values))[i].point = NULL;
		}
	(*p_b)[nb].number = (*p_a)[na].number;
//	DoneSpecial = TRUE;
	return(OK);
	}


int PutZeros(int nseq_current, char toofast,double **p_im,unsigned long **p_maxcol,double maxseq,double numberzeros,int *p_nmax,int kobj) {
	// kobj only for checking. Value is wrong if object is a silence or empty
	unsigned long ip,iplot,ipnew,k,kmax;
	char overstrike;
	double i,i2,j;
	int nseq,nseqplot,oldnseq,new_method;

	overstrike = FALSE;
	if(numberzeros > 0.) {
		if(kobj < 0) {
			BPPrintMessage(0,odError,"=> Err. PutZeros(). kobj < 0 (%d)\n",kobj);
			TellSkipped();
			return(MISSED);
			}
		if(kobj < 2) nseq = nseq_current; // 2025-01-16
		else nseq = (*p_Instance)[kobj].nseq;
		if(nseq >= Maxconc) {
			BPPrintMessage(0,odError,"=> Err. PutZeros(). nseq >= Maxconc\n");
			TellSkipped();
			return(MISSED);
			}
		i = i2 = (*p_im)[nseq];
		ip = Class(i);
		kmax = Class(numberzeros);
		new_method = 1;
		if(trace_toofast) 
			BPPrintMessage(1,odInfo,"PutZeros() kobj = %d nseq = %d i = %.2f Class(i) = %ld kmax = %ld toofast = %d, numberzeros = %.2f, new_method = %d\n",kobj,nseq,i,(long)ip,kmax,(int)toofast,numberzeros,new_method);
		if(new_method) { // Created by BB 2021-03-22
			for(k = 1; k <= kmax; k++) {
				ipnew = ip + k;
				if(toofast) continue;
				if(ipnew > maxseq) {
					if(ipnew < (1.005 * (maxseq + 1.))) {
						BPPrintMessage(1,odInfo,"Adjusted ipnew (%ld) to %.0f (object #%d)\n",ipnew,maxseq,kobj);
						ipnew = maxseq;
						}
					else {
						BPPrintMessage(0,odError,"=> Err. PutZeros() new method. nseq = %ld ipnew = %u  maxseq = %.1f\n",(long)nseq,(long)ipnew,maxseq);
						return(ABORT);
						}
					}
				oldnseq = nseq;
				Plot(INTIME,&nseqplot,&iplot,&overstrike,FALSE,p_nmax,p_maxcol,p_im,p_Seq,
					&nseq,maxseq,ipnew,0);
				nseq = oldnseq;
				}
		/*	i += (1 + numberzeros - Kpress);
			(*p_im)[nseq] = i;
			(*p_maxcol)[nseq] = Class((*p_im)[nseq]);
			for(j=Kpress; j <= numberzeros; j += Kpress) { i2 += Kpress; }
			if(kobj < 20 && kobj > 0) BPPrintMessage(0,odInfo,"kobj = %d delta_im1 = %.3f\n",kobj,(*p_im)[nseq]-(i2 + 1. + numberzeros - j)); */
			// 2026-12-13 This loop could be replaced by "i + 1. + numberzeros - Kpress", the same value in exact arithmetic, but with fractional
			// rests the rounding of that order of additions put positions on the other side of a column boundary (items #9 and #35 of
			// -da.nestedPolymetry, #31 of -da.tryMinimise): this one gave exact dates - checked by Claude
			for(j=Kpress; j <= numberzeros; j += Kpress) { i += Kpress; }
			(*p_im)[nseq] = i + 1. + numberzeros - j;
			(*p_maxcol)[nseq] = Class((*p_im)[nseq]);
			}
		else { // Creates rounding errors
			for(j=Kpress; j <= numberzeros; j += Kpress) {
				i += Kpress;
				ip = Class(i);
				if(toofast) continue;
				if(ip > maxseq) {
					if(ip < (1.005 * (maxseq + 1.))) {
						ip = maxseq;
						}
					else {
						BPPrintMessage(0,odError,"=> Err. PutZeros() old method. nseq=%ld (*p_im)[nseq]=%.1f ip=%u  maxseq=%.1f\n",(long)nseq,i,ip,maxseq);
						return(ABORT);
						}
					}
				oldnseq = nseq;
				Plot(INTIME,&nseqplot,&iplot,&overstrike,FALSE,p_nmax,p_maxcol,p_im,p_Seq,
					&nseq,maxseq,ip,0);
				nseq = oldnseq;
				}
			(*p_im)[nseq] = i + 1. + numberzeros - j;
			(*p_maxcol)[nseq] = Class((*p_im)[nseq]);
			}
		// This final value, when incremented with Kpress, is the position of the next streak to
		// ... place objects on.
		}
	return(OK);
	}


int ShowProgress(int k) {
	return(OK);
	if(!ShowMessages || ((k % 50) != 0)) return(OK);
	PleaseWait();
	my_sprintf(Message,"Time-objects created: %ld.  Estimated: %ld",(long)k,(long)(MaxObjects-1));
	// FlashInfo(Message);
	return(OK);
	}


int TellSkipped(void) {
	if(!ToldSkipped) {
		ToldSkipped = TRUE;
	//	BPPrintMessage(0,odError,"=> Some objects have been skipped. Quantization should be reduced to avoid it.\n");
		}
	return(OK);
	}

int ShowPhaseDiagram(int nmax,unsigned long* imaxseq) {
	int iseq,nseq,k;
	for(nseq=0; nseq <= nmax; nseq++) {
		BPPrintMessage(1,odInfo,"[%d] ",nseq);
		for(iseq = ZERO; iseq <= imaxseq[nseq]; iseq++) {
			k = PhaseCell(p_Seq,nseq,iseq);
			if(k == 0) BPPrintMessage(1,odInfo,"_");
			else if(k == 1) BPPrintMessage(1,odInfo,"-");
			else if(k == -1) BPPrintMessage(1,odInfo,"|");
			else BPPrintMessage(1,odInfo,"%d",k);
			}
		BPPrintMessage(1,odInfo,"\n");
		}
	return(OK);
	}

int MakeEmptyTokensSilent(tokenbyte ***pp_buff,double *p_maxseqapprox) {
	unsigned long id;
	tokenbyte m,p,j;
	for(id = ZERO; ;id += 2) {
		m = (**pp_buff)[id];
		p = (**pp_buff)[id+1];
		if(m == TEND && p == TEND) break;
		if(trace_make_silent) BPPrintMessage(0,odInfo,"@@@ m = %d, p = %d\n",m,p);
		j = p;
		if(j < 0) j = -j;
		if(trace_make_silent && j > 0 && j < Jbol && m > 1) BPPrintMessage(0,odInfo,"@@@ Sound-object « %s », m = %d, p = %d, Jbol = %d, SilentObject = %d\n",*(*p_Bol)[j],m,p,Jbol,(*p_SilentObject)[j]);
		if(m == T4) { // 2026-03-23
			if(trace_make_silent)
				BPPrintMessage(0,odInfo,"@@@ Variable « %s » converted to silent sound-object\n",*(*p_Var)[p]);
			int oldJbol = Jbol;
			p = CreateBol(TRUE,FALSE,(char**)(*p_Var)[p],FALSE,FALSE,BOL);
			if(Jbol > oldJbol) {
				ResizeObjectSpace(FALSE,Jbol,0);
				SetDefaultObjectProperties(p); // 2026-11-08 Otherwise uninitialised - fixed by Claude
				if(trace_diagram)
					BPPrintMessage(0,odInfo,"Incremented Jbol = %ld\n",(long)Jbol);
				}
			(**pp_buff)[id] = T47;
			(**pp_buff)[id+1] = p;
			(*p_maxseqapprox) += 4.0;
			MaxObjects++;
			MySetHandleSize((Handle*)&p_Instance,(Size)MaxObjects * sizeof(SoundObjectInstanceParameters));
			MySetHandleSize((Handle*)&p_ObjectSpecs,(Size)MaxObjects * sizeof(objectspecs**));
			MySetHandleSize((Handle*)&p_Articul,(Size)MaxObjects * sizeof(short));
			// 2026-11-08 The new instance was left uninitialised, including the pointer contparameters.values - fixed by Claude
			memset(&(*p_Instance)[MaxObjects-1],0,sizeof(SoundObjectInstanceParameters));
			(*p_ObjectSpecs)[MaxObjects-1] = NULL;
			(*p_Articul)[MaxObjects-1] = 0;
			(*p_Tref)[p] = ZERO; (*p_Dur)[p] = 1000L;
			if(trace_make_silent) BPPrintMessage(0,odInfo,"@@@ Creating silent sound-object from variable, m = %d, p = %d\n",m,p);
			CreateSilentSoundObject(p);
			continue;
			}
		if(m != T3 || p < 2 || p >= Jbol || (*p_SilentObject)[p]) continue;
		if(trace_make_silent) BPPrintMessage(0,odInfo,"@@@ MIDIsize = %ld, CsoundSize = %ld, Tref = %ld, Dur = %ld\n",(*p_MIDIsize)[p],(*p_CsoundSize)[p],(*p_Tref)[p],(*p_Dur)[p]);
		if((*p_MIDIsize)[p] > ZERO || (*p_CsoundSize)[p] > ZERO) continue;

		if((*p_Tref)[p] > ZERO) {
			if(trace_make_silent) BPPrintMessage(0,odInfo,"@@@ Striated silent sound-object « %s »,Tref = %ld, Dur = %ld; RescaleMode = %d\n",*(*p_Bol)[p],(*p_Tref)[p],(*p_Dur)[p],(*p_RescaleMode)[p]);
			(*p_Dur)[p] = (*p_Tref)[p];
			CreateSilentSoundObject(p);
			continue;
			}
		if(trace_make_silent) BPPrintMessage(0,odInfo,"@@@ Smooth silent sound-object « %s »,Tref = %ld, Dur = %ld; RescaleMode = %d\n",*(*p_Bol)[p],(*p_Tref)[p],(*p_Dur)[p],(*p_RescaleMode)[p]);
		(*p_Tref)[p] = ZERO; (*p_Dur)[p] = 1000L;
		CreateSilentSoundObject(p);
		if(trace_diagram)
			BPPrintMessage(0,odInfo,"@@@ Created silent sound-object « %s » for m = %d\n",*(*p_Bol)[p],m);
		}
	return OK;
	}

int CreateSilentSoundObject(int p) {
	if(trace_make_silent) BPPrintMessage(0,odInfo,"@@@ Creating silent sound-object « %s », Tref  = %ld\n",*(*p_Bol)[p],(*p_Tref)[p]);
	(*p_SilentObject)[p] = TRUE;
	(*p_MIDIsize)[p] = (*p_CsoundSize)[p] = ZERO;
	(*p_Type)[p] = 0;
	if((*p_Tref)[p] == ZERO) { // Created from a variable or an undeclared terminal
		(*p_Dur)[p] = 1000L;
		(*p_OkExpand)[p] = (*p_OkCompress)[p] = (*p_OkRelocate)[p] = TRUE;
		(*p_BreakTempo)[p] = TRUE;
		(*p_FixScale)[p] = (*p_ContBeg)[p] = (*p_ContEnd)[p] = (*p_TruncBeg)[p] = (*p_TruncEnd)[p] = (*p_AlphaCtrl)[p] = (*p_ForceIntegerCycles)[p] = (*p_Spoken)[p] = FALSE;
		(*p_PivType)[p] = PIVBEG; (*p_PivMode)[p] = FIXVALUE;
		(*p_PreRollMode)[p] = (*p_PostRollMode)[p] = PERCENT;
		(*p_MaxDelay)[p] = (*p_MaxForward)[p] = ZERO;
		(*p_RescaleMode)[p] = OK_RESCALE;
		(*p_AlphaMin)[p] = 0; (*p_AlphaMax)[p] = 100.;
		(*p_DelayMode)[p] = (*p_ForwardMode)[p] = (*p_ContBegMode)[p] = (*p_ContEndMode)[p] = FIXVALUE;
		(*p_CoverBegMode)[p] = (*p_CoverEndMode)[p] = (*p_TruncBegMode)[p] = (*p_TruncEndMode)[p] = PERCENT;
		(*p_CyclicMode)[p] = IRRELEVANT;
		(*p_MaxBegGap)[p] = (*p_MaxEndGap)[p] = Infpos;
		(*p_CoverBeg)[p] = (*p_CoverEnd)[p] = TRUE;
		(*p_MaxCoverBeg)[p] = (*p_MaxCoverEnd)[p] = 100L;
		(*p_MaxTruncBeg)[p] = (*p_MaxTruncEnd)[p] = 0L;
		(*p_PivPos)[p] = (*p_PreRoll)[p] = (*p_PostRoll)[p] = (*p_CyclicAfter)[p] = ZERO;
		}
	else (*p_Dur)[p] = (*p_Tref)[p];
	return OK;
	}