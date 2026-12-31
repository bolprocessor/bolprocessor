// GetRelease.c (BP3)
// WARNING: Record carefully any change done here as it may take ages to trace bad consequences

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

// WARNING: Record carefully any change done here as it may take ages to trace bad consequences

int ResetProject(int init) {
	long count;
	int i,w,r;
	Handle ptr;

	if(check_memory_use) BPPrintMessage(0,odInfo,"Before ResetProject() MemoryUsed = %ld\n",(long)MemoryUsed);
	for(w=0; w < WMAX; w++) {
		// just clearing the name of all files enough ? - akozar 20130830
		FileName[w][0] = '\0';
		}
	NotSaidKpress = TRUE;
	IgnoreUndefinedVariables = TRUE;
	ToldAboutPianoRoll = FALSE;
	if(init && !ScriptExecOn) {
	/*	if(!ScriptExecOn) {
			WindowParID[iSettings] = ParIDbp2;
			TheVRefNum[iSettings] = RefNumbp2;
			} */
	//	if(InitButtons() != OK) return(MISSED);
		if(LoadSettings(NULL, TRUE) == ABORT) return(ABORT);
	/*	for(w=0; w < WMAX; w++) {
			switch(w) {
				case wGrammar:
				case wData:
				case wAlphabet:
				case wStartString:
				case wInteraction:
				case wGlossary:
				case wTimeBase:
				case iWeights:
				case iSettings:
				case iObjects:
				case wCsoundResources:
				case wMIDIorchestra:
					TheVRefNum[w] = RefNumStartUp;
					WindowParID[w] = ParIDstartup;
					break;
				}
			} */
		}

	if(ReleaseScaleSpace() != OK) return(MISSED);
	if(ReleaseProduceStackSpace() != OK) return(MISSED);
	if(ReleaseObjectPrototypes() != OK) return(MISSED);
	if(ReleaseGrammarSpace(&Gram,TRUE) != OK) return(MISSED);
	if(ReleaseVariableSpace() != OK) return(MISSED);
	if(ReleaseAlphabetSpace() != OK) return(MISSED);
	if(ReleasePatternSpace() != OK) return(MISSED);
	// if(ReleaseGlossarySpace() != OK) return(MISSED);
	if(init && (ReleaseScriptSpace() != OK)) return(MISSED);
	if(ReleaseConstants() != OK) return(MISSED);

	ItemNumber = ZERO;
	ptr = (Handle) p_Initbuff;
	MyDisposeHandle(&ptr);
	p_Initbuff = NULL;
	for(i=0; i <= MAXCHAN; i++) {
		PressRate[i] = SamplingRate;
		PitchbendRate[i] = SamplingRate;
		ModulationRate[i] = SamplingRate;
		VolumeRate[i] = SamplingRate;
		PanoramicRate[i] = SamplingRate;
		VolumeControl[i] = VolumeController;
		PitchbendRange[i] = DeftPitchbendRange;
		PanoramicControl[i] = PanoramicController;
		}
	LastAction = NO;
	if(TraceMemory && check_memory_use) {
		my_sprintf(Message,"New project memory use: %ld [leaked: %ld]",
			(long) MemoryUsed,(long)MemoryUsed - MemoryUsedInit);
		ShowMessage(TRUE, wMessage, Message);
		}
	return OK;
	}


int ResetScriptQueue(void) {
	// Reset the (stacked) list of scripts currently being executed
	int i;
	Handle ptr;

	ScriptExecOn = 0;
	if(p_StringList != NULL) {
		for(i=0; i < (MyGetHandleSize((Handle)p_StringList) / sizeof(char**)); i++) {
			ptr = (Handle) (*p_StringList)[i];
			MyDisposeHandle(&ptr);
			}
		}
	MyDisposeHandle((Handle*)pp_StringList);
	SizeStringList = 10; NrStrings = 0;
	if((p_StringList=(char****)GiveSpace((Size)(SizeStringList * sizeof(char**))))
		== NULL) return(ABORT);
	for(i=0; i < SizeStringList; i++) (*p_StringList)[i] = NULL;
	return OK;
	}


int ReleasePhaseDiagram(int nmax,unsigned long*** pp_imaxseq) {
	int i,k,nseq;
	p_list **ptag,**newptag;
	Handle ptr;

	ptr = (Handle) p_T;
	MyDisposeHandle(&ptr);
	p_T = NULL;
	MyDisposeHandle((Handle*)pp_imaxseq);
	if(p_Seq != NULL) {
		for(nseq = 0; nseq < (MyGetHandleSize((Handle)p_Seq) / sizeof(long**)); nseq++) {
			ptr = (Handle) (*p_Seq)[nseq];
			MyDisposeHandle(&ptr);
			}
		ptr = (Handle) p_Seq;
		MyDisposeHandle(&ptr);
		p_Seq = NULL;
		}
		
	if(p_Instance != NULL) {
		for(k = 0; k < (MyGetHandleSize((Handle)p_Instance) / sizeof(SoundObjectInstanceParameters)); k++) {
			for(i = 0; i < (*p_Instance)[k].contparameters.number; i++) {
				if((*((*p_Instance)[k].contparameters.values))[i].imax > ZERO) {
			//		BPPrintMessage(0,odInfo,"@§& i = %d, k = %d\n",i,k);
					ptr = (Handle) (*((*p_Instance)[k].contparameters.values))[i].point;
					MyDisposeHandle(&ptr);
					}
				}
			ptr = (Handle) (*p_Instance)[k].contparameters.values;
			MyDisposeHandle(&ptr);
			}
		}
		
	if(p_ObjectSpecs != NULL) {
		for(i=0; i < (MyGetHandleSize((Handle)p_ObjectSpecs) / sizeof(objectspecs**)); i++) {
			if((*p_ObjectSpecs)[i] != NULL) {
				if(WaitList(i) != NULL) {
					ptag = WaitList(i);
					if((**ptag).p != NULL) {
						do {
							newptag = (**ptag).p;
							MyDisposeHandle((Handle*)&ptag);
							ptag = newptag;
							}
						while(ptag != NULL);
						WaitList(i) = NULL;	// Already disposed of
						}
					else {
						MyDisposeHandle((Handle*)&ptag);
						WaitList(i) = NULL;
						}
					}
				if(ObjScriptLine(i) != NULL) {
					ptag = ObjScriptLine(i);
					if((**ptag).p != NULL) {
						do {
							newptag = (**ptag).p;
							MyDisposeHandle((Handle*)&ptag);
							ptag = newptag;
							}
						while(ptag != NULL);
						ObjScriptLine(i) = NULL;	// Already disposed of
						}
					else {
						MyDisposeHandle((Handle*)&ptag);
						ObjScriptLine(i) = NULL;
						}
					}
				if(SwitchState(i) != NULL) {
					ptr = (Handle) SwitchState(i);
					MyDisposeHandle(&ptr);
					SwitchState(i) = NULL;
					}
				ptr = (Handle) (*p_ObjectSpecs)[i];
				MyDisposeHandle(&ptr);
				(*p_ObjectSpecs)[i] = NULL;
				}
			
			}
		ptr = (Handle) p_ObjectSpecs;
		MyDisposeHandle(&ptr);
		p_ObjectSpecs = NULL;
		}
/*	ptr = (Handle) p_Instance;
	MyDisposeHandle(&ptr);
	p_Instance = NULL;
	BPPrintMessage(0,odInfo,"§§§ p_Instance = NULL\n"); */
	return OK;
	}

int ReleaseAlphabetSpace(void) {
	int j,jmax;
	Handle ptr;
	CompiledGr = FALSE;
	NoAlphabet = TRUE; Jfunc = 0;
	if(p_Bol == NULL) jmax = 0;
	else jmax = Jbol;
	// jmax = MyGetHandleSize((Handle)p_Bol) / sizeof(char**);
	for(j=0; j < jmax; j++) {
	//	BPPrintMessage(0,odInfo,"(*p_Bol)[j] = %s, j = %d, Jbol = %d\n",*((*p_Bol)[j]),j,Jbol);
		ptr = (Handle)(*p_Bol)[j];
		MyDisposeHandle(&ptr);
		}
	ptr = (Handle) p_Bol;
	MyDisposeHandle(&ptr);
	p_Bol = NULL;
	if(p_Image == NULL) jmax = 0;
	else {
		jmax = MyGetHandleSize((Handle)p_Image) / sizeof(int**);
		if(p_Homo == NULL) BPPrintMessage(0,odError,"=> Err. ReleaseAlphabetSpace(). p_Image = NULL");
		}
	for(j=0; j < jmax; j++) {
		ptr = (Handle)(*p_Image)[j];
		MyDisposeHandle(&ptr);
		(*p_Image)[j] = NULL;
		}
	if(p_Homo == NULL) jmax = 0;
	else jmax = MyGetHandleSize((Handle)p_Homo) / sizeof(int**);
	for(j=0; j < jmax; j++) {
		ptr = (Handle)(*p_Homo)[j];
		MyDisposeHandle(&ptr);
		(*p_Homo)[j] = NULL;
		}
	if(p_NoteImage == NULL) jmax = 0;
	else jmax = MyGetHandleSize((Handle)p_NoteImage) / sizeof(int**);
	for(j=0; j < jmax; j++) {
		ptr = (Handle)(*p_NoteImage)[j];
		MyDisposeHandle(&ptr);
		(*p_NoteImage)[j] = NULL;
		}
	ptr = (Handle) p_Image;
	MyDisposeHandle(&ptr);
	p_Image = NULL;
	ptr = (Handle) p_NoteImage;
	MyDisposeHandle(&ptr);
	p_NoteImage = NULL;
	ptr = (Handle) p_Homo;
	MyDisposeHandle(&ptr);
	p_Homo = NULL;
	Jbol = Jhomo = 0;
	return OK;
	}


int ReleasePatternSpace(void) {
	int j;
	Handle ptr;

	for(j=0; j < (MyGetHandleSize((Handle)p_Patt) / sizeof(char**)); j++) {
		ptr = (Handle) (*p_Patt)[j];
		MyDisposeHandle(&ptr);
		}
	ptr = (Handle) p_Patt;
	MyDisposeHandle(&ptr);
	p_Patt = NULL;
	ptr = (Handle) p_Ppatt;
	MyDisposeHandle(&ptr);
	p_Ppatt = NULL;
	ptr = (Handle) p_Qpatt;
	MyDisposeHandle(&ptr);
	p_Qpatt = NULL;
	Jpatt = 0; CompiledPt = FALSE;
	return OK;
	}

int ReleaseGrammarSpace(t_gram* p_gram,int all) {
	int igram,irul,j;
	t_rule rule;
	p_flaglist **h,**h1;
	Handle ptr;
	int result = OK;
	if(p_gram->number_gram >= 1 && p_gram->p_subgram != NULL) {
		for(igram=1; igram < (MyGetHandleSize((Handle)p_gram->p_subgram) / sizeof(t_subgram));
																				igram++) {
			if((*(p_gram->p_subgram))[igram].p_rule != NULL) {
				for(irul=1; irul < (MyGetHandleSize((Handle)(*(p_gram->p_subgram))[igram].p_rule)
						/ sizeof(t_rule)); irul++) {
					rule = (*((*(p_gram->p_subgram))[igram].p_rule))[irul];
					if(rule.p_leftcontext != NULL) {
						ptr = (Handle)
					(*((*((*(p_gram->p_subgram))[igram].p_rule))[irul].p_leftcontext))->p_arg;
						MyDisposeHandle(&ptr);
						ptr = (Handle)
								(*((*(p_gram->p_subgram))[igram].p_rule))[irul].p_leftcontext;
						MyDisposeHandle(&ptr);
						}
					if(rule.p_rightcontext != NULL) {
						ptr = (Handle)
					(*((*((*(p_gram->p_subgram))[igram].p_rule))[irul].p_rightcontext))->p_arg;
						MyDisposeHandle(&ptr);
						ptr = (Handle)
								(*((*(p_gram->p_subgram))[igram].p_rule))[irul].p_rightcontext;
						MyDisposeHandle(&ptr);
						}
					ptr = (Handle) (*((*(p_gram->p_subgram))[igram].p_rule))[irul].p_leftarg;
					MyDisposeHandle(&ptr);
					ptr = (Handle) (*((*(p_gram->p_subgram))[igram].p_rule))[irul].p_rightarg;
					MyDisposeHandle(&ptr);
					h = (*((*(p_gram->p_subgram))[igram].p_rule))[irul].p_leftflag;
					if(h != NULL) {
				//		BPPrintMessage(0,odInfo, "left flags\n");
						do {
							if((**h).x > Jflag || (**h).x < 0) {
								my_sprintf(Message,"=> Err in flag list. ");
								BPPrintMessage(0,odError,"%s",Message);
								break;
								}
							h1 = (**h).p;
							MyDisposeHandle((Handle*)&h);
							h = h1;
							}
						while(h != NULL);
						}
					h = (*((*(p_gram->p_subgram))[igram].p_rule))[irul].p_rightflag;
					if(h != NULL) {
						do {
							if((**h).x > Jflag || (**h).x < 0) {
								my_sprintf(Message,"=> Err in flag list. ");
								BPPrintMessage(0,odError,"%s",Message);
								break;
								}
							h1 = (**h).p;
							MyDisposeHandle((Handle*)&h);
							h = h1;
							}
						while(h != NULL);
						}
					}
				ptr = (Handle) (*(p_gram->p_subgram))[igram].p_rule;
				MyDisposeHandle(&ptr);
				(*(p_gram->p_subgram))[igram].p_rule = NULL;
				}
			}
		ptr = (Handle) p_gram->p_subgram;
		MyDisposeHandle(&ptr);
		p_gram->p_subgram = NULL;
		}
	if(all) {
		// 2026-12-05 The INIT: instructions are released only here and by CompileGrammar() before a new compilation: grammars are compiled in Gram_compile,
		// copied to Gram, and ReleaseGrammarSpace(&Gram_compile,FALSE) disposed of them, so they were never executed - fixed by Claude
		ptr = (Handle) p_InitScriptLine;
		MyDisposeHandle(&ptr);
		p_InitScriptLine = NULL;
		MaxRul = 0;
		MaxGram = 0;
		N_err = 0;
		CompiledGr = FALSE;
		BolsInGrammar = 0;
		InitThere = 0;
		}
	p_gram->number_gram = 0;
	p_gram->trueBP = p_gram->hasTEMP = p_gram->hasproc = FALSE;
	FirstTime = FALSE;
	if(all) result = ReleaseFlagSpace();
	return(result);
	}

int ReleaseFlagSpace(void) {
	int j;
	Handle ptr;
	if(p_Flagname != NULL) {
		if(Jflag > 0) {
			for(j=1; j < (MyGetHandleSize((Handle)p_Flagname) / sizeof(char**)); j++) {
				ptr = (Handle) (*p_Flagname)[j];
				MyDisposeHandle(&ptr);
				}
			}
		ptr = (Handle) p_Flagname;
		MyDisposeHandle(&ptr);
		p_Flagname = NULL;
		}
	Jflag = MaxFlag = 0;
	ptr = (Handle) p_Flag;
	MyDisposeHandle(&ptr);
	p_Flag = NULL;
	CompiledGr = FALSE;
	return OK;
	}


int ReleaseVariableSpace(void) {
	int j;
	Handle ptr;
	if(p_Var != NULL) {
		for(j=0; j < (MyGetHandleSize((Handle)p_Var) / sizeof(char**)); j++) {
			ptr = (Handle) (*p_Var)[j];
			MyDisposeHandle(&ptr);
			}
		}
	ptr = (Handle) p_Var;
	MyDisposeHandle(&ptr);
	p_Var = NULL;
	ptr = (Handle) p_VarStatus;
	MyDisposeHandle(&ptr);
	p_VarStatus = NULL;
	Jvar = MaxVar = 0;
	CompiledGr = FALSE;
	return OK;
	}


int ReleaseScriptSpace(void) {
	int j;
	Handle ptr;

	if(p_Script != NULL) {
		for(j=0; j < (MyGetHandleSize((Handle)p_Script) / sizeof(char**)); j++) {
			ptr = (Handle) (*p_Script)[j];
			MyDisposeHandle(&ptr);
			}
		ptr = (Handle) p_Script;
		MyDisposeHandle(&ptr);
		p_Script = NULL;
		}
	Jscriptline = 0;
	Jinscript = 0; // also impossible to execute script instructions from interaction
	CompiledGr = FALSE;
	return(OK);
	}


int ReleaseScaleSpace(void) {
	int i_scale;
	Handle ptr;
	for(i_scale = 1; i_scale <= NumberScales; i_scale++) {
		if((*Scale)[i_scale].tuningratio != NULL) {
			ptr = (Handle) (*Scale)[i_scale].tuningratio;
			MyDisposeHandle(&ptr);
			(*Scale)[i_scale].tuningratio = NULL;
			}
		if((*Scale)[NumberScales].label != NULL) {
			ptr = (Handle) (*Scale)[NumberScales].label;
			MyDisposeHandle(&ptr);
			(*Scale)[NumberScales].label = NULL;
			}
		}
	if(Scale != NULL) {
		ptr = (Handle) Scale;
		MyDisposeHandle(&ptr);
		Scale = NULL;
		}
	return(OK);
	}

int ReleaseProduceStackSpace(void) {
	Handle ptr;

	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed start ReleaseProduceStackSpace = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	ptr = (Handle) p_MemGram;
	MyDisposeHandle(&ptr);
	p_MemGram = NULL;
	ptr = (Handle) p_MemRul;
	MyDisposeHandle(&ptr);
	p_MemRul = NULL;
	ptr = (Handle) p_MemPos;
	MyDisposeHandle(&ptr);
	p_MemPos = NULL;
	ptr = (Handle) p_LastStackIndex;
	MyDisposeHandle(&ptr);
	p_LastStackIndex = NULL;
	ptr = (Handle) p_ItemStart;
	MyDisposeHandle(&ptr);
	p_ItemStart = NULL;
	ptr = (Handle) p_ItemEnd;
	MyDisposeHandle(&ptr);
	p_ItemEnd = NULL;
	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed end ReleaseProduceStackSpace = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	return(OK);
	}


int ReleaseConstants(void) {
	int j,maxparam;
	Handle ptr;

	if(p_StringConstant == NULL) goto MORE;

	maxparam = (MyGetHandleSize((Handle)p_StringConstant) / sizeof(char**));

	for(j=0; j < maxparam; j++) {
		ptr = (Handle) (*p_StringConstant)[j];
		MyDisposeHandle(&ptr);
		}
	ptr = (Handle) p_StringConstant;
	MyDisposeHandle(&ptr);
	p_StringConstant = NULL;

MORE:
	ptr = (Handle) p_NumberConstant;
	MyDisposeHandle(&ptr);
	p_NumberConstant = NULL;
	return(OK);
	}


int ReleaseCsoundInstruments(void) {
	int i,j;
	Handle ptr;

	for(j=0; j < Jinstr; j++) {
		ptr = (Handle)(*pp_CsInstrumentName)[j];
		MyDisposeHandle(&ptr);
		ptr = (Handle)(*pp_CsInstrumentComment)[j];
		MyDisposeHandle(&ptr);
		for(i=0; i < (*p_CsInstrument)[j].ipmax; i++) {
			if((*p_CsInstrument)[j].paramlist == NULL) {
				BPPrintMessage(0,odError,"=> Err. ReleaseCsoundInstruments(). (*p_CsInstrument)[j].paramlist == NULL");
				break;
				}
			ptr = (Handle) (*((*p_CsInstrument)[j].paramlist))[i].name;
			MyDisposeHandle(&ptr);
			ptr = (Handle) (*((*p_CsInstrument)[j].paramlist))[i].comment;
			MyDisposeHandle(&ptr);
			}
		ptr = (Handle) (*p_CsInstrument)[j].paramlist;
		MyDisposeHandle(&ptr);
		}
	for(i = 0; i < MaxCsoundTables; i++) {
		ptr = (Handle) (*p_CsoundTables)[i];
		MyDisposeHandle(&ptr);
		}
	MyDisposeHandle((Handle*)&p_CsoundTables);
	MyDisposeHandle((Handle*)&p_CsInstrument);
	MyDisposeHandle((Handle*)&pp_CsInstrumentName);
	MyDisposeHandle((Handle*)&pp_CsInstrumentComment);
	MyDisposeHandle((Handle*)&p_CsInstrumentIndex);
	MyDisposeHandle((Handle*)&p_CsPitchFormat);
	MyDisposeHandle((Handle*)&p_CsDilationRatioIndex);
	MyDisposeHandle((Handle*)&p_CsAttackVelocityIndex);
	MyDisposeHandle((Handle*)&p_CsReleaseVelocityIndex);
	MyDisposeHandle((Handle*)&p_CsPitchIndex);
	MyDisposeHandle((Handle*)&p_CsPitchBendStartIndex);
	MyDisposeHandle((Handle*)&p_CsVolumeStartIndex);
	MyDisposeHandle((Handle*)&p_CsPressureStartIndex);
	MyDisposeHandle((Handle*)&p_CsModulationStartIndex);
	MyDisposeHandle((Handle*)&p_CsPanoramicStartIndex);
	MyDisposeHandle((Handle*)&p_CsPitchBendEndIndex);
	MyDisposeHandle((Handle*)&p_CsVolumeEndIndex);
	MyDisposeHandle((Handle*)&p_CsPressureEndIndex);
	MyDisposeHandle((Handle*)&p_CsModulationEndIndex);
	MyDisposeHandle((Handle*)&p_CsPanoramicEndIndex);
	for(i=0; i < 6; i++) {
		MyDisposeHandle((Handle*)&(p_CsPitchBend[i]));
		MyDisposeHandle((Handle*)&(p_CsVolume[i]));
		MyDisposeHandle((Handle*)&(p_CsPressure[i]));
		MyDisposeHandle((Handle*)&(p_CsModulation[i]));
		MyDisposeHandle((Handle*)&(p_CsPanoramic[i]));
		}
	Jinstr = 0;
	return(OK);
	}


int ResizeCsoundInstrumentsSpace(int howmany) {
	int i,j;
	char **ptr;

	if(howmany != Jinstr) CompiledCsObjects = CompiledRegressions = 0;
	
	if(howmany == 0) {
		BPPrintMessage(0,odError,"=> Err. ResizeCsoundInstrumentsSpace(). howmany == 0\n");
		return(ReleaseCsoundInstruments());
		}
	if(Jinstr == 0) {
		if((p_CsoundTables=(char****) GiveSpace((Size)2 *sizeof(char**))) == NULL) return(ABORT);
		// MaxCsoundTables = 10;
		for(i=0; i < MaxCsoundTables; i++) (*p_CsoundTables)[i] = NULL;
		if((p_CsInstrument=(CsoundInstrument**) GiveSpace((Size)howmany * sizeof(CsoundInstrument))) == NULL) return(ABORT);
		if((p_CsInstrumentIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsPitchFormat=(char**) GiveSpace((Size)howmany * sizeof(char))) == NULL) return(ABORT);
		if((p_CsDilationRatioIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsAttackVelocityIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsReleaseVelocityIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsPitchIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsPitchBendStartIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsVolumeStartIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsPressureStartIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsModulationStartIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsPanoramicStartIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsPitchBendEndIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsVolumeEndIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsPressureEndIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsModulationEndIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((p_CsPanoramicEndIndex=(int**) GiveSpace((Size)howmany * sizeof(int))) == NULL) return(ABORT);
		if((pp_CsInstrumentName=(char****) GiveSpace((Size)howmany * sizeof(char**))) == NULL) return(ABORT);
		if((pp_CsInstrumentComment=(char****) GiveSpace((Size)howmany * sizeof(char**))) == NULL) return(ABORT);
		for(i=0; i < 6; i++) {
			if((p_CsPitchBend[i]=(double**) GiveSpace((Size)howmany * sizeof(double))) == NULL) return(ABORT);
			if((p_CsVolume[i]=(double**) GiveSpace((Size)howmany * sizeof(double))) == NULL) return(ABORT);
			if((p_CsPressure[i]=(double**) GiveSpace((Size)howmany * sizeof(double))) == NULL) return(ABORT);
			if((p_CsModulation[i]=(double**) GiveSpace((Size)howmany * sizeof(double))) == NULL) return(ABORT);
			if((p_CsPanoramic[i]=(double**) GiveSpace((Size)howmany * sizeof(double))) == NULL) return(ABORT);
			}
		}
	for(j = howmany; j < Jinstr; j++) {
		// Downsizing
		ptr = (*pp_CsInstrumentName)[j];
		MyDisposeHandle((Handle*)&ptr);
		(*pp_CsInstrumentName)[j] = NULL;
		ptr = (*pp_CsInstrumentComment)[j];
		MyDisposeHandle((Handle*)&ptr);
		(*pp_CsInstrumentComment)[j] = NULL;
		for(i=0; i < (*p_CsInstrument)[j].ipmax; i++) {
			if((*p_CsInstrument)[j].paramlist == NULL) {
				BPPrintMessage(0,odError,"=> Err. ResizeCsoundInstrumentsSpace(). (*p_CsInstrument)[j].paramlist == NULL");
				break;
				}
			ptr = (*((*p_CsInstrument)[j].paramlist))[i].name;
			MyDisposeHandle((Handle*)&ptr);
			ptr = (*((*p_CsInstrument)[j].paramlist))[i].comment;
			MyDisposeHandle((Handle*)&ptr);
			}
		ptr = (char**)(*p_CsInstrument)[j].paramlist;
		MyDisposeHandle((Handle*)&ptr);
		(*p_CsInstrument)[j].paramlist = NULL;
		}

	if(MySetHandleSize((Handle*)&p_CsInstrument,(Size)howmany * sizeof(CsoundInstrument)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsInstrumentIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsPitchFormat,(Size)howmany * sizeof(char)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsDilationRatioIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsAttackVelocityIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsReleaseVelocityIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsPitchIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsPitchBendStartIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsVolumeStartIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsPressureStartIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsModulationStartIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsPanoramicStartIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsPitchBendEndIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsVolumeEndIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsPressureEndIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsModulationEndIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&p_CsPanoramicEndIndex,(Size)howmany * sizeof(int)) != OK) return(ABORT);

	if(MySetHandleSize((Handle*)&pp_CsInstrumentName,(Size)howmany * sizeof(char**)) != OK) return(ABORT);
	if(MySetHandleSize((Handle*)&pp_CsInstrumentComment,(Size)howmany * sizeof(char**)) != OK) return(ABORT);

	for(i=0; i < 6; i++) {
		if(MySetHandleSize((Handle*)&(p_CsPitchBend[i]),(Size)howmany * sizeof(double)) != OK) return(ABORT);
		if(MySetHandleSize((Handle*)&(p_CsVolume[i]),(Size)howmany * sizeof(double)) != OK) return(ABORT);
		if(MySetHandleSize((Handle*)&(p_CsPressure[i]),(Size)howmany * sizeof(double)) != OK) return(ABORT);
		if(MySetHandleSize((Handle*)&(p_CsModulation[i]),(Size)howmany * sizeof(double)) != OK) return(ABORT);
		if(MySetHandleSize((Handle*)&(p_CsPanoramic[i]),(Size)howmany * sizeof(double)) != OK) return(ABORT);
		}

	for(j=Jinstr; j < howmany; j++) {
		if((ptr=(char**) GiveSpace((Size)2L * sizeof(char))) == NULL) return(ABORT);
		(*pp_CsInstrumentName)[j] = ptr;
		strcpy((*((*pp_CsInstrumentName)[j])),"");
		if((ptr=(char**) GiveSpace((Size)2L * sizeof(char))) == NULL) return(ABORT);
		(*pp_CsInstrumentComment)[j] = ptr;
		strcpy((*((*pp_CsInstrumentComment)[j])),"");
		ResetCsoundInstrument(j,NO,YES);
		}
	if(howmany >= MAXINS) {
		BPPrintMessage(0,odError,"=> Too many Csound instruments in this performance (max %d). Reduce the number in your attached '-cs' file!\n",MAXINS);
		}
	Jinstr = howmany;
	if(iCsoundInstrument >= Jinstr) iCsoundInstrument = 0;
	return(OK);
	}


int ReleaseObjectPrototypes(void) {
	int i,j,maxsounds,max;
	Handle ptr;

	return OK; // For the moment, as the following tends to crash

	maxsounds = Jbol + Jpatt;
	if(pp_MIDIcode == NULL) max = 0;
	else max = MyGetHandleSize((Handle) pp_MIDIcode) / sizeof(MIDIcode**);
	// BPPrintMessage(0,odInfo,"@@@ max = %d\n",max);
	for(j = 2; j < max; j++) {
		// Here we also release time-patterns
	/*	if((*pp_MIDIcode)[j] != NULL) {
			for(i=0; i < (*p_MIDIsize)[j]; i++) {
				ptr = (Handle) (*((*pp_MIDIcode)[j]))[i];
				if(MyDisposeHandle(&ptr) != OK) return(ABORT);
				}
			} */
		ptr = (Handle) (*pp_MIDIcode)[j];
		if(MyDisposeHandle(&ptr) != OK) return(ABORT);
		(*pp_MIDIcode)[j] = NULL;
		(*p_MIDIsize)[j]  = ZERO;
		ptr = (Handle) (*pp_CsoundTime)[j];
		if(MyDisposeHandle(&ptr) != OK) return(ABORT);
		(*pp_CsoundTime)[j] = NULL;
		ptr = (Handle) (*pp_Comment)[j];
		if(MyDisposeHandle(&ptr) != OK) return(ABORT);
		(*pp_Comment)[j] = NULL;
		ptr = (Handle) (*pp_CsoundScoreText)[j];
		if(MyDisposeHandle(&ptr) != OK) return(ABORT);
		(*pp_CsoundScoreText)[j] = NULL;
		if((*pp_CsoundScore)[j] != NULL) {
			for(i=0; i < (*p_CsoundSize)[j]; i++) {
				ptr = (Handle) (*((*pp_CsoundScore)[j]))[i].h_param;
				if(MyDisposeHandle(&ptr) != OK) return(ABORT);
				(*((*pp_CsoundScore)[j]))[i].h_param = NULL;
				}
			}
		ptr = (Handle) (*pp_CsoundScore)[j];
		if(MyDisposeHandle(&ptr) != OK) return(ABORT);
		(*pp_CsoundScore)[j] = NULL;
		(*p_CsoundSize)[j] = ZERO;
		}
	/* ptr = (Handle) p_MIDIsize;
	if(MyDisposeHandle(&ptr) != OK) return(ABORT); */

	// if(DoSystem() != OK) return(ABORT);
	if(ResizeObjectSpace(YES,2,0) != OK) return(ABORT);

	Created[iObjects] = FALSE;
	ObjectMode = ObjectTry = FALSE;

	// BPPrintMessage(0,odInfo,"ReleaseObjectPrototypes() worked fine\n");
	return(OK);
	}

int ClearObjectSpace(void) { // NOT USED
	MyDisposeHandle((Handle*)&p_Type);
	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed (a) = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	MyDisposeHandle((Handle*)&p_FixScale);
	MyDisposeHandle((Handle*)&p_OkExpand);
	MyDisposeHandle((Handle*)&p_OkCompress);
	MyDisposeHandle((Handle*)&p_AlphaMin);
	MyDisposeHandle((Handle*)&p_AlphaMax);
	MyDisposeHandle((Handle*)&p_OkRelocate);
	MyDisposeHandle((Handle*)&p_BreakTempo);
	MyDisposeHandle((Handle*)&p_OkTransp);
	MyDisposeHandle((Handle*)&p_OkArticul);
	MyDisposeHandle((Handle*)&p_OkVolume);
	MyDisposeHandle((Handle*)&p_OkPan);
	MyDisposeHandle((Handle*)&p_OkMap);
	MyDisposeHandle((Handle*)&p_OkVelocity);
	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed (b) = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	MyDisposeHandle((Handle*)&p_ContBeg);
	MyDisposeHandle((Handle*)&p_ContEnd);
	MyDisposeHandle((Handle*)&p_CoverBeg);
	MyDisposeHandle((Handle*)&p_CoverEnd);
	MyDisposeHandle((Handle*)&p_TruncBeg);
	MyDisposeHandle((Handle*)&p_TruncEnd);
	MyDisposeHandle((Handle*)&p_PivType);
	MyDisposeHandle((Handle*)&p_PivMode);
	MyDisposeHandle((Handle*)&p_RescaleMode);
	MyDisposeHandle((Handle*)&p_DelayMode);
	MyDisposeHandle((Handle*)&p_ForwardMode);
	MyDisposeHandle((Handle*)&p_ContBegMode);
	MyDisposeHandle((Handle*)&p_ContEndMode);
	MyDisposeHandle((Handle*)&p_CoverBegMode);
	MyDisposeHandle((Handle*)&p_CoverEndMode);
	MyDisposeHandle((Handle*)&p_TruncBegMode);
	MyDisposeHandle((Handle*)&p_TruncEndMode);
	MyDisposeHandle((Handle*)&p_PreRollMode);
	MyDisposeHandle((Handle*)&p_PostRollMode);
	MyDisposeHandle((Handle*)&p_CyclicMode);
	MyDisposeHandle((Handle*)&p_StrikeAgain);
	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed (c) = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	MyDisposeHandle((Handle*)&p_CompiledCsoundScore);
//	MyDisposeHandle((Handle*)&p_DiscardNoteOffs);
	MyDisposeHandle((Handle*)&p_ForceIntegerCycles);
	MyDisposeHandle((Handle*)&p_Spoken);
	MyDisposeHandle((Handle*)&p_PivPos);
	MyDisposeHandle((Handle*)&p_PreRoll);
	MyDisposeHandle((Handle*)&p_PostRoll);
	MyDisposeHandle((Handle*)&p_CyclicAfter);
	MyDisposeHandle((Handle*)&p_MaxDelay);
	MyDisposeHandle((Handle*)&p_MaxForward);
	MyDisposeHandle((Handle*)&p_MaxBegGap);
	MyDisposeHandle((Handle*)&p_MaxEndGap);
	MyDisposeHandle((Handle*)&p_MaxCoverBeg);
	MyDisposeHandle((Handle*)&p_MaxCoverEnd);
	MyDisposeHandle((Handle*)&p_MaxTruncBeg);
	MyDisposeHandle((Handle*)&p_MaxTruncEnd);
	MyDisposeHandle((Handle*)&p_AlphaCtrl);
	MyDisposeHandle((Handle*)&p_AlphaCtrlNr);
	MyDisposeHandle((Handle*)&p_AlphaCtrlChan);
	MyDisposeHandle((Handle*)&p_MIDIsize);
	MyDisposeHandle((Handle*)&p_CsoundSize);
	MyDisposeHandle((Handle*)&p_Ifrom);
	MyDisposeHandle((Handle*)&p_Quan);
	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed (d) = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	MyDisposeHandle((Handle*)&p_DefaultChannel);
	MyDisposeHandle((Handle*)&p_PasteDone);
	MyDisposeHandle((Handle*)&p_Tref);
	MyDisposeHandle((Handle*)&p_Tpict);
	MyDisposeHandle((Handle*)&p_Resolution);
	MyDisposeHandle((Handle*)&p_CsoundInstr);
	MyDisposeHandle((Handle*)&p_CsoundInstrumentMode);
	MyDisposeHandle((Handle*)&p_CsoundTempo);
	MyDisposeHandle((Handle*)&p_Dur);
	MyDisposeHandle((Handle*)&p_SilentObject);
	MyDisposeHandle((Handle*)&pp_MIDIcode);
	MyDisposeHandle((Handle*)&pp_CsoundTime);
	MyDisposeHandle((Handle*)&pp_Comment);
	MyDisposeHandle((Handle*)&pp_CsoundScoreText);
	MyDisposeHandle((Handle*)&pp_CsoundScore);
	return(OK);
	}

int MakeSoundObjectSpace(void) {
	int i,j,jmax,**ptr;
	MIDIcode **ptr1;
	Milliseconds **ptr2;
	
	// BPPrintMessage(0,odInfo, "Running MakeSoundObjectSpace()\n");

	jmax = Jbol;
	// 2026-11-08 Arrays are zeroed: for objects without a prototype, most properties were never set,
	// so the output depended on the contents of memory (it differed in ASAN builds) - fixed by Claude
	// BPPrintMessage(0,odInfo,"@@@ jmax = %d\n",jmax);

	if(MySetHandleSize((char***)&p_Bol,(Size)jmax *sizeof(char**)) != OK) return(ABORT);
	if((p_Type = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_FixScale = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_OkExpand = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_OkCompress = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_AlphaMin = (double**) GiveZeroedSpace((Size) jmax *sizeof(double))) == NULL) goto ERR;
	if((p_AlphaMax = (double**) GiveZeroedSpace((Size) jmax *sizeof(double))) == NULL) goto ERR;
	if((p_OkRelocate = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_BreakTempo = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_OkTransp = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_OkArticul = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_OkVolume = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_OkPan = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_OkMap = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_OkVelocity = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_ContBeg = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_ContEnd = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_CoverBeg = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_CoverEnd = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_TruncBeg = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_TruncEnd = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_PivType = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_PivMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_RescaleMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_DelayMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_ForwardMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_ContBegMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_ContEndMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_CoverBegMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_CoverEndMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_TruncBegMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_TruncEndMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_PreRollMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_PostRollMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_CyclicMode = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_StrikeAgain = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_CompiledCsoundScore = (int**) GiveZeroedSpace((Size) jmax *sizeof(int))) == NULL) goto ERR;
//	if((p_DiscardNoteOffs = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_ForceIntegerCycles = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_Spoken = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR; // 2026-12-20 Spoken objects get prosody (Prosody.c)
	if((p_PivPos = (float**) GiveZeroedSpace((Size) jmax *sizeof(float))) == NULL) goto ERR;
	if((p_PreRoll = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_PostRoll = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_CyclicAfter = (float**) GiveZeroedSpace((Size) jmax *sizeof(float))) == NULL) goto ERR;
	if((p_MaxDelay = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_MaxForward = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_MaxBegGap = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_MaxEndGap = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_MaxCoverBeg = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_MaxCoverEnd = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_MaxTruncBeg = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_MaxTruncEnd = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;

	if((p_AlphaCtrl = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_AlphaCtrlNr = (int**) GiveZeroedSpace((Size) jmax *sizeof(int))) == NULL) goto ERR;
	if((p_AlphaCtrlChan = (int**) GiveZeroedSpace((Size) jmax *sizeof(int))) == NULL) goto ERR;

	if((p_MIDIsize = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_CsoundSize = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_Ifrom = (int**) GiveZeroedSpace((Size) jmax *sizeof(int))) == NULL) goto ERR;
	if((p_Quan = (double**) GiveZeroedSpace((Size) jmax *sizeof(double))) == NULL) goto ERR;
	if((p_DefaultChannel = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_PasteDone = (char**) GiveZeroedSpace((Size) jmax *sizeof(char))) == NULL) goto ERR;
	if((p_Tref = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_Tpict = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_Resolution = (int**) GiveZeroedSpace((Size) jmax *sizeof(int))) == NULL) goto ERR;
	if((p_CsoundInstr = (int**) GiveZeroedSpace((Size) jmax *sizeof(int))) == NULL) goto ERR;
	if((p_CsoundInstrumentMode = (int**) GiveZeroedSpace((Size) jmax *sizeof(int))) == NULL) goto ERR;
	if((p_CsoundTempo = (float**) GiveZeroedSpace((Size) jmax *sizeof(float))) == NULL) goto ERR;

	if((p_Dur = (long**) GiveZeroedSpace((Size) jmax *sizeof(long))) == NULL) goto ERR;
	if((p_SilentObject = (short**) GiveZeroedSpace((Size) jmax *sizeof(short))) == NULL) goto ERR;
	if((pp_MIDIcode = (MIDIcode****) GiveZeroedSpace((Size) jmax *sizeof(MIDIcode**))) == NULL) goto ERR;
	if((pp_CsoundTime = (Milliseconds****) GiveZeroedSpace((Size) jmax *sizeof(Milliseconds**))) == NULL) goto ERR;
	if((pp_Comment = (char****) GiveZeroedSpace((Size) jmax *sizeof(char**))) == NULL) goto ERR;
	if((pp_CsoundScoreText = (char****) GiveZeroedSpace((Size) jmax *sizeof(char**))) == NULL) goto ERR;
	if((pp_CsoundScore = (CsoundLine****) GiveZeroedSpace((Size) jmax *sizeof(CsoundLine**))) == NULL) goto ERR;
	
	for(j = 2; j < jmax; j++) { // 2026-03-21
		(*p_MIDIsize)[j] = (*p_CsoundSize)[j] = ZERO;
		(*p_DefaultChannel)[j] = 0;
		(*p_SilentObject)[j] = FALSE;
		(*p_Tref)[j] = (*p_Dur)[j] = ZERO;
		}

	for(j = 0; j < 2 ; j++) {
		(*p_MIDIsize)[j] = (*p_CsoundSize)[j] = ZERO;
		(*p_Ifrom)[j] = 0; (*p_Type)[j] = 0;
		(*p_PivPos)[j] = (*p_CyclicAfter)[j] = 0.;
		(*p_CyclicMode)[j] = IRRELEVANT;
		(*p_PreRoll)[j] = (*p_PostRoll)[j] = ZERO;
		(*p_AlphaCtrlNr)[j] = 0; (*p_AlphaCtrlChan)[j] = 1;
		(*pp_MIDIcode)[j] = NULL; (*pp_CsoundTime)[j] = NULL;
		(*pp_Comment)[j] = (*pp_CsoundScoreText)[j] = NULL;
		(*pp_CsoundScore)[j] = NULL;
		(*p_CoverBeg)[j] = (*p_CoverEnd)[j] = (*p_OkRelocate)[j] = (*p_OkExpand)[j]
			= (*p_OkCompress)[j] = TRUE;
		(*p_StrikeAgain)[j] = -1;
		(*p_CompiledCsoundScore)[j] = 1;
		(*p_OkTransp)[j] = (*p_OkPan)[j] = (*p_OkMap)[j] = (*p_OkVolume)[j] = (*p_OkArticul)[j]
			= (*p_OkVelocity)[j] = (*p_PasteDone)[j] = FALSE;
		(*p_BreakTempo)[j] = TRUE;
		(*p_FixScale)[j] = (*p_ContBeg)[j] = (*p_ContEnd)[j]
			= (*p_TruncBeg)[j] = (*p_TruncEnd)[j] = (*p_AlphaCtrl)[j] = (*p_ForceIntegerCycles)[j] = (*p_Spoken)[j] = FALSE;
		(*p_PivType)[j] = 1; (*p_PivMode)[j] = FIXVALUE;
		(*p_PreRollMode)[j] = (*p_PostRollMode)[j] = PERCENT;
		(*p_MaxDelay)[j] = (*p_MaxForward)[j] = ZERO;
		(*p_RescaleMode)[j] = PERCENT;
		(*p_AlphaMin)[j] = 0; (*p_AlphaMax)[j] = 100.;
			(*p_DelayMode)[j] = (*p_ForwardMode)[j]
				= (*p_ContBegMode)[j] = (*p_ContEndMode)[j] = FIXVALUE;
			(*p_CoverBegMode)[j] = (*p_CoverEndMode)[j] = (*p_TruncBegMode)[j]
				= (*p_TruncEndMode)[j] = PERCENT;
		(*p_CyclicMode)[j] = IRRELEVANT;
		(*p_MaxBegGap)[j] = (*p_MaxEndGap)[j] = Infpos;
		(*p_MaxCoverBeg)[j] = (*p_MaxCoverEnd)[j] = 100L;
		(*p_MaxTruncBeg)[j] = (*p_MaxTruncEnd)[j] = 0L;
		(*p_Tref)[j] = ZERO;
		(*p_Resolution)[j] = 1;
		(*p_Dur)[j] = (*p_PivPos)[j] = (*p_PreRoll)[j] = (*p_PostRoll)[j] = (*p_CyclicAfter)[j] = ZERO;
		(*p_SilentObject)[j] = FALSE;
		(*p_DefaultChannel)[j] = (*p_Quan)[j] = 0;
		(*p_Tpict)[j] = Infneg;
		(*p_CsoundInstr)[j] = 0;
		(*p_CsoundInstrumentMode)[j] = -1;
		}
	(*p_Tref)[1] = (*p_Dur)[1] = 1000L;
	(*p_OkPan)[1] = (*p_OkVolume)[1] = (*p_OkMap)[1] = (*p_OkVelocity)[1] = TRUE;

	// Silence should have (empty) MIDI and TIME
	// (these are used if silence is preceded by synchro tag)

	if((ptr1 = (MIDIcode**) GiveSpace((Size)sizeof(MIDIcode))) == NULL) goto ERR;
	(*pp_MIDIcode)[1] = ptr1;
	(*((*pp_MIDIcode)[1]))[0].time = ZERO;
	(*((*pp_MIDIcode)[1]))[0].byte = TimingClock;
	(*((*pp_MIDIcode)[1]))[0].sequence = 0;

	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed end MakeSoundObjectSpace = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	return(OK);

	ERR:
	return(ABORT);
	}


int SetDefaultObjectProperties(int j) {
	// Default properties of sound-object j: no MIDI or Csound content, no Ok… flags
	// 2026-11-08 Taken out of ResizeObjectSpace() so that callers creating a new bol, such as
	// MakeEmptyTokensSilent() and Encode(), can set them; otherwise these properties were read
	// uninitialised (e.g. p_OkVolume) and the output depended on the contents of memory - fixed by Claude
	(*p_MIDIsize)[j] = (*p_CsoundSize)[j] = ZERO;
	(*p_Ifrom)[j] = 0;
	(*p_Type)[j] = 0;
	(*pp_MIDIcode)[j] = NULL;
	(*pp_CsoundTime)[j] = NULL;
	(*pp_Comment)[j] = (*pp_CsoundScoreText)[j] = NULL;
	(*pp_CsoundScore)[j] = NULL;
	(*p_AlphaCtrlNr)[j] = 0;
	(*p_AlphaCtrlChan)[j] = 1;
	(*p_CoverBeg)[j] = (*p_CoverEnd)[j] = (*p_PasteDone)[j] = FALSE;
	(*p_OkRelocate)[j] = FALSE;
	(*p_OkExpand)[j] = (*p_OkCompress)[j] = TRUE;
	(*p_StrikeAgain)[j] = -1;
	(*p_CompiledCsoundScore)[j] = 0; 
	(*p_ContBeg)[j] = (*p_ContEnd)[j] = (*p_OkTransp)[j] = (*p_OkPan)[j] = (*p_OkMap)[j] = (*p_OkVelocity)[j] = (*p_OkArticul)[j] = (*p_OkVolume)[j] = FALSE;
	(*p_BreakTempo)[j] = TRUE;
	(*p_FixScale)[j] = (*p_TruncBeg)[j] = (*p_TruncEnd)[j] = (*p_AlphaCtrl)[j] = (*p_ForceIntegerCycles)[j] = (*p_Spoken)[j] = FALSE;
	(*p_PivType)[j] = 1;
	(*p_PivMode)[j] = FIXVALUE;
	(*p_PreRollMode)[j] = (*p_PostRollMode)[j] = PERCENT;
	(*p_MaxDelay)[j] = (*p_MaxForward)[j] = ZERO;
	(*p_RescaleMode)[j] = PERCENT;
	(*p_AlphaMin)[j] = 0;
	(*p_AlphaMax)[j] = 100.;
	(*p_DelayMode)[j] = (*p_ForwardMode)[j] = (*p_ContBegMode)[j] = (*p_ContEndMode)[j] = FIXVALUE;
	(*p_CoverBegMode)[j] = (*p_CoverEndMode)[j] = (*p_TruncBegMode)[j] = (*p_TruncEndMode)[j] = PERCENT;
	(*p_CyclicMode)[j] = IRRELEVANT;
	(*p_MaxBegGap)[j] = (*p_MaxEndGap)[j] = Infpos;
	(*p_MaxCoverBeg)[j] = (*p_MaxCoverEnd)[j] = ZERO;
	(*p_MaxTruncBeg)[j] = (*p_MaxTruncEnd)[j] = (*p_PivPos)[j] = (*p_PreRoll)[j] = (*p_PostRoll)[j] = (*p_CyclicAfter)[j] = ZERO;
	(*p_Tref)[j] = ZERO;
	(*p_Dur)[j] = 1000L;
	(*p_SilentObject)[j] = FALSE;
	(*p_Resolution)[j] = 1;
	(*p_CsoundInstr)[j] = 0;
	(*p_CsoundInstrumentMode)[j] = -1;
	(*p_DefaultChannel)[j] = (*p_Quan)[j] = 0;
	(*p_Tpict)[j] = Infneg;
	return OK;
	}


int ResizeObjectSpace(int reset,int maxsounds,int addbol) {
	// FORMER WARNING: Beware that if resizing down you should first dispose
	// (*pp_MIDIcode)[j]), (*pp_CsoundTime)[j],
	// (*pp_Comment)[j]) and (*pp_CsoundScoreText)[j] and (*pp_CsoundScore)[j]
	// for unreachable values of j
	// NOW WE DO IT IN THE PROCEDURE

	int j;
	Handle ptr;

	// BPPrintMessage(0,odInfo, "Running ResizeSoundObjectSpace() for maxsounds = %d, Jbol = %d, reset = %d addbol = %d\n",maxsounds,Jbol,reset,addbol);
	
	if(maxsounds < Jbol) maxsounds = Jbol; // 2026-03-20

	if(maxsounds < Jbol) { // Obsolete
		BPPrintMessage(0,odInfo,"maxsounds = %ld Jbol = %ld\n",(long)maxsounds,(long)Jbol);
		for(j = maxsounds; j < Jbol; j++) {
			ptr = (Handle)(*pp_MIDIcode)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_MIDIcode)[j] = NULL;
			ptr = (Handle)(*pp_CsoundTime)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_CsoundTime)[j] = NULL;
			ptr = (Handle)(*pp_Comment)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_Comment)[j] = NULL;
			ptr = (Handle)(*pp_CsoundScoreText)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_CsoundScoreText)[j] = NULL;
			ptr = (Handle)(*pp_CsoundScore)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_CsoundScore)[j] = NULL;
			}
		}
	MySetHandleSize((Handle*)&p_Type,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_FixScale,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_OkExpand,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_OkCompress,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_AlphaMin,(Size)maxsounds*sizeof(double));
	MySetHandleSize((Handle*)&p_AlphaMax,(Size)maxsounds*sizeof(double));
	MySetHandleSize((Handle*)&p_OkRelocate,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_BreakTempo,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_OkTransp,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_OkArticul,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_OkVolume,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_OkPan,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_OkMap,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_OkVelocity,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_ContBeg,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_ContEnd,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_CoverBeg,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_CoverEnd,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_TruncBeg,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_TruncEnd,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_PivType,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_PivMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_RescaleMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_DelayMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_ForwardMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_ContBegMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_ContEndMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_CoverBegMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_CoverEndMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_TruncBegMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_TruncEndMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_PreRollMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_PostRollMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_CyclicMode,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_StrikeAgain,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_CompiledCsoundScore,(Size)maxsounds*sizeof(int));
//	MySetHandleSize((Handle*)&p_DiscardNoteOffs,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_ForceIntegerCycles,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_Spoken,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_PivPos,(Size)maxsounds*sizeof(float));
	MySetHandleSize((Handle*)&p_PreRoll,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_PostRoll,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_CyclicAfter,(Size)maxsounds*sizeof(float));
	MySetHandleSize((Handle*)&p_MaxDelay,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_MaxForward,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_MaxBegGap,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_MaxEndGap,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_MaxCoverBeg,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_MaxCoverEnd,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_MaxTruncBeg,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_MaxTruncEnd,(Size)maxsounds*sizeof(long));

	MySetHandleSize((Handle*)&p_AlphaCtrl,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_AlphaCtrlNr,(Size)maxsounds*sizeof(int));
	MySetHandleSize((Handle*)&p_AlphaCtrlChan,(Size)maxsounds*sizeof(int));

	MySetHandleSize((Handle*)&p_MIDIsize,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_CsoundSize,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_Ifrom,(Size)maxsounds*sizeof(int));
	MySetHandleSize((Handle*)&p_Quan,(Size)maxsounds*sizeof(double));
	MySetHandleSize((Handle*)&p_DefaultChannel,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_PasteDone,(Size)maxsounds*sizeof(char));
	MySetHandleSize((Handle*)&p_Tref,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_Tpict,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_Resolution,(Size)maxsounds*sizeof(int));
	MySetHandleSize((Handle*)&p_CsoundInstr,(Size)maxsounds*sizeof(int));
	MySetHandleSize((Handle*)&p_CsoundInstrumentMode,(Size)maxsounds*sizeof(int));
	MySetHandleSize((Handle*)&p_CsoundTempo,(Size)maxsounds*sizeof(float));

	MySetHandleSize((Handle*)&p_Dur,(Size)maxsounds*sizeof(long));
	MySetHandleSize((Handle*)&p_SilentObject,(Size)maxsounds*sizeof(short));
	MySetHandleSize((Handle*)&pp_MIDIcode,(Size)maxsounds*sizeof(MIDIcode**));
	MySetHandleSize((Handle*)&pp_CsoundTime,(Size)maxsounds*sizeof(Milliseconds**));
	MySetHandleSize((Handle*)&pp_Comment,(Size)maxsounds*sizeof(char**));
	MySetHandleSize((Handle*)&pp_CsoundScoreText,(Size)maxsounds*sizeof(char**));
	MySetHandleSize((Handle*)&pp_CsoundScore,(Size)maxsounds*sizeof(CsoundLine**));
	reset = 0;
	if(reset) {
		for(j=2; j < Jbol && j < maxsounds; j++) {
			ptr = (Handle)(*pp_MIDIcode)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_MIDIcode)[j] = NULL;
			ptr = (Handle)(*pp_CsoundTime)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_CsoundTime)[j] = NULL;
			ptr = (Handle)(*pp_Comment)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			BPPrintMessage(0,odInfo,"OK 2\n");
			(*pp_Comment)[j] = NULL;
			ptr = (Handle)(*pp_CsoundScoreText)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_CsoundScoreText)[j] = NULL;
			ptr = (Handle)(*pp_CsoundScore)[j];
			if(MyDisposeHandle(&ptr) != OK) return(ABORT);
			(*pp_CsoundScore)[j] = NULL;
			if(ResetPrototype(j) != OK) return(ABORT);
			(*p_BreakTempo)[j] = TRUE;
			(*p_Type)[j] = 0;
			}
		}
	// Create objects for time patterns
//	if(Jbol < maxsounds && Nature_of_time == SMOOTH) { 
	if(Jbol < maxsounds) {  //  2026-04-06
		if(Jbol >= 2) j = Jbol;
		else j = 2;
		//	BPPrintMessage(0,odInfo,"Running time patterns in ResizeObjectSpace() Jbol = %ld maxsounds = %ld\n",(long)Jbol,(long)maxsounds);
		for (j = j; j < maxsounds; j++) {
			SetDefaultObjectProperties(j);
			if(j >= (Jbol + addbol)) {
				//	if(Jpatt <= 0 || p_Ppatt != NULL && p_Qpatt != NULL) {
				if(p_Ppatt != NULL && p_Qpatt != NULL) { // Fixed by BB 2022-02-20
					if((*p_Ppatt)[j - Jbol - addbol] < 100L || (*p_Qpatt)[j - Jbol - addbol] < 100L) {
						// BPPrintMessage(0,odInfo,"1) Jpatt = %d, Ppatt[%d] = %ld, Qpatt[%d] = %ld\n",Jpatt,j-Jbol-addbol,(long)(*p_Ppatt)[j-Jbol-addbol],j-Jbol-addbol,(long)(*p_Qpatt)[j-Jbol-addbol]);
						(*p_Ppatt)[j - Jbol - addbol] = 100L * (*p_Ppatt)[j - Jbol - addbol];
						(*p_Qpatt)[j - Jbol - addbol] = 100L * (*p_Qpatt)[j - Jbol - addbol];
						// BPPrintMessage(0,odInfo,"2) Jpatt = %d, Ppatt[%d] = %ld, Qpatt[%d] = %ld\n",Jpatt,j-Jbol-addbol,(long)(*p_Ppatt)[j-Jbol-addbol],j-Jbol-addbol,(long)(*p_Qpatt)[j-Jbol-addbol]);
						}
					(*p_Tref)[j] = (*p_Qpatt)[j-Jbol-addbol];
					(*p_Dur)[j] = (*p_Ppatt)[j-Jbol-addbol];
					my_sprintf(Message,"ResizeObjectSpace() j = %ld Dur = %ld Tref = %ld\n",(long)j,(long)(*p_Dur)[j],(long)(*p_Tref)[j]);
					// BPPrintMessage(0,odInfo,Message);
					}
				else BPPrintMessage(0,odError,"=> Err. ResizeObjectSpace(). Jpatt = %d, p_Ppatt or p_Qpatt = NULL\n",Jpatt);
				}
			}
		}
	return OK;
	}


int MakeEventSpace(unsigned long ***pp_imaxseq) {
	int nseq;
	long k;
	unsigned long maxconc2;

	maxconc2 = Maxconc + 20; // Added by BB 2021-03-23

	if((*pp_imaxseq = (unsigned long**) GiveSpace((Size)maxconc2 * sizeof(unsigned long))) == NULL)
		return(ABORT);
	if((p_Seq = (long****) GiveSpace((Size)maxconc2 * sizeof(long**))) == NULL)
		return(ABORT);
	for(nseq = 0; nseq < maxconc2; nseq++) (*p_Seq)[nseq] = NULL;

	// The following will be resized when MaxObjects is better known, in FillPhaseDiagram()

	// 2026-11-08 Zeroed: some fields of instances were read before being set, so the output depended on the contents of memory - fixed by Claude
	if((p_Instance = (SoundObjectInstanceParameters**) GiveZeroedSpace((Size)MaxObjects * sizeof(SoundObjectInstanceParameters))) == NULL)
		return(ABORT);	
	if((p_ObjectSpecs = (objectspecs****) GiveSpace((Size)MaxObjects * sizeof(objectspecs**)))
		== NULL) return(MISSED);
	for(k = 0; k < MaxObjects; k++) {
		(*p_ObjectSpecs)[k] = NULL;
		(*p_Instance)[k].contparameters.values = NULL;
		(*p_Instance)[k].contparameters.number = 0;
		}
	return OK;
	}


int GetPatternSpace(void) {
	int i,j,**ptr1;
	char **ptr2;

	if((p_Patt = (char****) GiveSpace((Size)(Jpatt) * sizeof(char**))) == NULL) return(ABORT);
	for(j=0; j < Jpatt; j++) (*p_Patt)[j] = NULL;
	if((p_Ppatt = (long**) GiveSpace((Size)(Jpatt) * sizeof(long))) == NULL) return(ABORT);
	if((p_Qpatt = (long**) GiveSpace((Size)(Jpatt) * sizeof(long))) == NULL) return(ABORT);
	return OK;
	}

int GetGrammarSpace(t_gram* p_gram) {
	long pos,posmax;
	int i,igram,newsubgram,maxrulesinsubgram,gap,numbergram;
	char *p,*q,**p_line;

	if(CheckEmergency() != OK) return(ABORT);
	if(p_Var == NULL && GetVariableSpace() != OK) return(ABORT);
	if(p_Flagname == NULL && GetFlagSpace() != OK) return(ABORT);
	if(p_Script == NULL && GetScriptSpace() != OK) return(ABORT);
	MaxGram = p_gram->number_gram = 0;
	numbergram = 1;
	pos = ZERO;
	posmax = GetTextLength(wGrammar);
	p_line = NULL; maxrulesinsubgram = 0;
	while(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) == OK) {
		if((*p_line)[0] == '\0') goto NEXTLINE;
		q = &(InitToken[0]);
		if(Match(TRUE,p_line,&q,4)) goto NEXTLINE;	// Found "INIT:"
		if((numbergram == 1) && (maxrulesinsubgram == 0)) {
			for(i=0; i < WMAX; i++) {
				if(FilePrefix[i][0] == '\0') continue;
				q = &(FilePrefix[i][0]);
				if(Match(TRUE,p_line,&q,4)) goto NEXTLINE;
				}
			q = PYTHON_PREFIX; // 2026-11-24
			if(Match(TRUE,p_line,&q,4)) goto NEXTLINE;
			q = LIGHTS_PREFIX; // 2026-12-29
			if(Match(TRUE,p_line,&q,4)) goto NEXTLINE;
			q = SYNTH_PREFIX; // 2026-12-31
			if(Match(TRUE,p_line,&q,4)) goto NEXTLINE;
			}
		if(Mystrcmp(p_line,"DATA:") == 0) goto END;
		if(Mystrcmp(p_line,"COMMENT:") == 0) goto END;
		if(Mystrcmp(p_line,"TIMEPATTERNS:") == 0) {
			do {
				if(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) != OK) goto END;
				if((*p_line)[0] == '\0') {
					goto NEXTLINE;
					}
				}
			while((*p_line)[0] != '-' || (*p_line)[1] != '-');
			goto NEXTLINE;
			}
		if(Mystrcmp(p_line,"TEMPLATES:") == 0) {
			do {
				if(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) != OK) goto END;
				if((*p_line)[0] == '\0') {
					goto NEXTLINE;
					}
				}
			while((*p_line)[0] != '-' || (*p_line)[1] != '-');
			goto NEXTLINE;
			}
		newsubgram = FALSE;
		if((*p_line)[0] == '-' && (*p_line)[MyHandleLen(p_line)-1] == '-') {
			newsubgram = TRUE;
			for(i=0; i < MAXARROW; i++) {
				if(strstr(*p_line,Arrow[i]) != NULLSTR) newsubgram = FALSE;
				}
			}
		if(newsubgram) {
			numbergram++;
			if(maxrulesinsubgram > MaxRul) MaxRul = maxrulesinsubgram;
			maxrulesinsubgram = 0;
			goto NEXTLINE;
			}
		maxrulesinsubgram++;
	NEXTLINE: ;
		}
	END:
	MyDisposeHandle((Handle*)&p_line);
	if(maxrulesinsubgram > MaxRul) MaxRul = maxrulesinsubgram;
	if((p_gram->p_subgram=(t_subgram**) GiveSpace((Size)(numbergram+1)*sizeof(t_subgram)))
							== NULL) return(ABORT);
	for(igram=1; igram <= numbergram; igram++) {
		(*(p_gram->p_subgram))[igram].p_rule = NULL;
		(*(p_gram->p_subgram))[igram].number_rule = 0;
		}
	MaxGram = numbergram;
	return OK;
	}


int GetAlphabetSpace(void) {
	int i,j,**ptr1;
	char **ptr2,**p_x;

	if(Jbol < 2) {
		BPPrintMessage(0,odError,"=> Err. GetAlphabetSpace(). Jbol < 2");
		return(ABORT);
		}
	if((p_x = (char**) GiveSpace((Size)((2) * sizeof(char)))) == NULL) {
		return(ABORT);
		}
	if((p_Bol = (char****) GiveSpace((Size)(Jbol) * sizeof(char**))) == NULL) return(ABORT);
	for(j=0; j < Jbol; j++) (*p_Bol)[j] = NULL;
	if(p_Image != NULL || p_NoteImage != NULL || p_Homo != NULL) {
		BPPrintMessage(0,odError,"=> Err. GetAlphabetSpace(). p_Image != NULL || p_NoteImage != NULL || p_Homo != NULL");
		return(ABORT);
		}
	// p_Image = p_NoteImage = NULL; p_Homo = NULL;
	/* if(Jhomo > 0) {
		if((p_Image = (int****) GiveSpace((Size)(Jhomo) * sizeof(int**))) == NULL)
			return(ABORT);
		if((p_NoteImage = (int****) GiveSpace((Size)(Jhomo) * sizeof(int**))) == NULL)
			return(ABORT);
		if((p_Homo = (char****) GiveSpace((Size)(Jhomo) * sizeof(char**))) == NULL) return(ABORT);
		} */
	/* for(i=0; i < Jhomo; i++) {
		if((ptr2 = (char**) GiveSpace((Size)HOMOSIZE)) == NULL) return(ABORT);
		(*p_Homo)[i] = ptr2;
		MystrcpyStringToTable(p_Homo,i,"\0");
	
		if((ptr1 = (int**) GiveSpace((Size)(Jbol) * sizeof(int))) == NULL) return(ABORT);
		(*p_Image)[i] = ptr1;
		for(j=0; j < Jbol; j++) (*((*p_Image)[i]))[j] = j;
	
		if((ptr1 = (int**) GiveSpace((Size)(128) * sizeof(int))) == NULL) return(ABORT);
		(*p_NoteImage)[i] = ptr1;
		for(j=0; j < 128; j++) (*((*p_NoteImage)[i]))[j] = 16384 + j;
		} */
	Jbol = 0; Jhomo = 0;
	MystrcpyStringToHandle(&p_x,"_");
	if(CreateBol(TRUE,FALSE,p_x,FALSE,FALSE,BOL) < 0) return(ABORT);
	MystrcpyStringToHandle(&p_x,"-");
	if(CreateBol(TRUE,FALSE,p_x,FALSE,FALSE,BOL) < 0) return(ABORT);
	MyDisposeHandle((Handle*)&p_x);
	return OK;
	}


int GetVariableSpace(void) {
	int i;
	if(ReleaseVariableSpace() != OK) return(ABORT);
	MaxVar = MAXVAR;
	if((p_Var = (char****) GiveSpace((Size)MaxVar * sizeof(char**))) == NULL) {
		return(ABORT);
		}
	if((p_VarStatus = (int**) GiveSpace((Size)MaxVar * sizeof(int))) == NULL) {
		return(ABORT);
		}
	for(i=0; i < MaxVar; i++) {
		(*p_Var)[i] = NULL; (*p_VarStatus)[i] = 0;
		}
	return OK;
	}


int GetFlagSpace(void) {
	int i;
	if(ReleaseFlagSpace() != OK) return(ABORT);
	MaxFlag = MAXFLAG;
	if((p_Flagname = (char****) GiveSpace((Size)MaxFlag * sizeof(char**))) == NULL) {
		return(ABORT);
		}
	for(i=0; i < MaxFlag; i++) (*p_Flagname)[i] = NULL;
	if((p_Flag = (long**) GiveSpace((Size)MaxFlag * sizeof(long))) == NULL) {
		return(ABORT);
		}
	return OK;
	}


int GetScriptSpace(void) {
	int i;
	if(ReleaseScriptSpace() != OK) return(ABORT);
	MaxScript = MAXEVENTSCRIPT;
	if((p_Script = (char****) GiveSpace((Size)MaxScript * sizeof(char**))) == NULL) {
		return(ABORT);
		}
	for(i=0; i < MaxScript; i++) (*p_Script)[i] = NULL;
	Jscriptline = 0;
	return OK;
	}


int CreateBuffer(tokenbyte*** pp_buff) {
	tokenbyte** ptr;

	BufferSize = DeftBufferSize;
	if(*pp_buff == NULL) {
		if((ptr=(tokenbyte**) GiveSpace((Size) MAXDISPL * sizeof(tokenbyte)))
			== NULL) return(ABORT);
		*pp_buff = ptr;
		}
	else {
		MySetHandleSize((Handle*)pp_buff,(Size) MAXDISPL * sizeof(tokenbyte));
		}
	(**pp_buff)[0] = (**pp_buff)[1] = TEND;
	return OK;
	}


int MakeComputeSpace(int maxderiv) {
	if(maxderiv < 2) {
		BPPrintMessage(0,odError,"=> Err. MakeComputeSpace()");
		maxderiv = 10;
		}
	if((p_MemGram == NULL) &&
		((p_MemGram = (int**) GiveSpace((Size)(maxderiv*sizeof(int)))) == NULL))
		return(ABORT);
	if((p_MemRul == NULL) &&
		((p_MemRul = (int**) GiveSpace((Size)(maxderiv*sizeof(int)))) == NULL))
		return(ABORT);
	if((p_MemPos == NULL) &&
		((p_MemPos = (long**) GiveSpace((Size)(maxderiv*sizeof(long)))) == NULL))
		return(ABORT);
	if((p_LastStackIndex == NULL) &&
		((p_LastStackIndex = (long**) GiveSpace((Size)(maxderiv*sizeof(long))))
			== NULL)) return(ABORT);
	if((p_ItemStart == NULL) &&
		((p_ItemStart = (long**) GiveSpace((Size)maxderiv*sizeof(long)))
			== NULL)) return(ABORT);
	if((p_ItemEnd == NULL) &&
		((p_ItemEnd = (long**) GiveSpace((Size)maxderiv*sizeof(long)))
			== NULL)) return(ABORT);
	return OK;
	}

/* int ReleaseComputeSpace(void)
{
MyDisposeHandle((Handle*)&p_MemGram); 
MyDisposeHandle((Handle*)&p_MemRul);
MyDisposeHandle((Handle*)&p_MemPos);
MyDisposeHandle((Handle*)&p_LastStackIndex);
MyDisposeHandle((Handle*)&p_ItemStart);
MyDisposeHandle((Handle*)&p_ItemEnd);
return(OK);
} */

int IncreaseComputeSpace(void) {
	Handle ptr;

	if(ThreeOverTwo(&MaxDeriv) != OK) return(ABORT);
	ptr = (Handle) p_MemGram;
	if(ptr == NULL) {
		BPPrintMessage(0,odError,"=> Err. IncreaseComputeSpace(). ptr = NULL");
		return(ABORT);
		}
	if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
	p_MemGram = (int**) ptr;
	ptr = (Handle) p_MemRul;
	if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
	p_MemRul = (int**) ptr;
	ptr = (Handle) p_MemPos;
	if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
	p_MemPos = (long**) ptr;
	ptr = (Handle) p_LastStackIndex;
	if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
	p_LastStackIndex = (long**) ptr;
	ptr = (Handle) p_ItemStart;
	if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
	p_ItemStart = (long**) ptr;
	ptr = (Handle) p_ItemEnd;
	if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
	p_ItemEnd = (long**) ptr;
	return OK;
	}


int CheckTerminalSpace(void) {
	int i,j,oldjbol;
	int **ptr;
	char **p_x;

	if(p_Bol == NULL) oldjbol = 0;
	else oldjbol = MyGetHandleSize((Handle)p_Bol) / sizeof(char**);
	if((p_x = (char**) GiveSpace((Size)((2) * sizeof(char)))) == NULL) {
		return(ABORT);
		}
	if(Jbol > oldjbol) {
		CompiledPt = FALSE;
		MySetHandleSize((Handle*)&p_Bol,(Size)Jbol*sizeof(char**));
		for(i=oldjbol; i < Jbol; i++) {
			(*p_Bol)[i] = NULL;
			}
		for(i=0; i < Jhomo; i++) {
			ptr = (*p_Image)[i];
			MySetHandleSize((Handle*)&ptr,(Size)Jbol*sizeof(int));
			(*p_Image)[i] = ptr;
			// Every homomorphism is set to identity
			for(j=oldjbol; j < Jbol; j++) (*((*p_Image)[i]))[j] = j;
			}
		}
	if(Jbol < 2) {
		Jbol = Jhomo = 0;
		MystrcpyStringToHandle(&p_x,"_");
		if(CreateBol(TRUE,FALSE,p_x,FALSE,FALSE,BOL) < 0) return(ABORT);
		MystrcpyStringToHandle(&p_x,"-");
		if(CreateBol(TRUE,FALSE,p_x,FALSE,FALSE,BOL) < 0) return(ABORT);
		}
	MyDisposeHandle((Handle*)&p_x);
	return OK;
	}


int ResetVariables(int w) {
	// Reset status of variables
	int j;

	if(p_VarStatus == NULL) return(OK);
	if(p_Var == NULL) {
		BPPrintMessage(0,odError,"=> Err. ResetVariables(). p_Var = NULL");
		return(ABORT);
		}
	if(w != wGrammar && w != wGlossary) return(MISSED);
	for(j=1; j < (MyGetHandleSize((Handle)p_VarStatus) / sizeof(int)); j++) {
		if(w == wGrammar) (*p_VarStatus)[j] = (*p_VarStatus)[j] & (4+8);
	//	if(w == wGlossary) (*p_VarStatus)[j] = (*p_VarStatus)[j] & (1+2);
		}
	return(OK);
	}


int KillSubTree(node n) {
	arc a,**h_a,**newh_a;
	Handle ptr;

	h_a = n.p;
	while(h_a != NULL) {
		a = **h_a;
		KillSubTree(**a.p);
		ptr = (Handle) a.p;
		MyDisposeHandle(&ptr);
		newh_a = a.next;
		MyDisposeHandle((Handle*)&h_a);
		h_a = newh_a;
		}
	n.accept = FALSE;
	n.p = NULL;
	return(OK);
	}


int ClearLockedSpace(void) {
	long i;

	for(i=0; i < MaxProc; i++) {
		MyUnlock((Handle)(*p_GramProcedure)[i]);
		MyDisposeHandle((Handle*)&(*p_GramProcedure)[i]);
		}
	MyUnlock((Handle)p_GramProcedure);
	MyDisposeHandle((Handle*)&p_GramProcedure);

	for(i=0; i < MaxPerformanceControl; i++) {
		MyUnlock((Handle)(*p_PerformanceControl)[i]);
		MyDisposeHandle((Handle*)&(*p_PerformanceControl)[i]);
		}
	MyUnlock((Handle)p_PerformanceControl);
	MyDisposeHandle((Handle*)&p_PerformanceControl);

	for(i=0; i < 127; i++) {
		MyUnlock((Handle)(*p_GeneralMIDIpatch)[i]);
		MyDisposeHandle((Handle*)&(*p_GeneralMIDIpatch)[i]);
		}
	MyUnlock((Handle)p_GeneralMIDIpatch);
	MyDisposeHandle((Handle*)&p_GeneralMIDIpatch);

	for(i=0; i < MAXHTMLDIACR; i++) {
		MyUnlock((Handle)(*p_Diacritical)[i]);
		MyDisposeHandle((Handle*)&(*p_Diacritical)[i]);
		}
	MyUnlock((Handle)p_Diacritical);
	MyDisposeHandle((Handle*)&p_Diacritical);

	MyUnlock((Handle)p_HTMLdiacritical);
	MyDisposeHandle((Handle*)&p_HTMLdiacritical);

	return(OK);
	}


int CheckBuffer(unsigned long i,unsigned long *p_maxi,tokenbyte ***pp_c) {
	tokenbyte **ptr;
	double size;

	while(i > (*p_maxi)) {
		size = ((*p_maxi) * 3.) / 2.;
		if(size >= (double) ULONG_MAX) {
			BPPrintMessage(0,odError,"=> Structure is getting too large. Task will be cancelled\n");
			return(ABORT);
			}
		(*p_maxi) = size;
		ptr = (*pp_c);
		if((ptr=(tokenbyte**) IncreaseSpace((Handle)ptr)) == NULL) {
			return(ABORT);
			}
		(*pp_c) = ptr;
		}
	return(OK);
	}


/*	FIXME ? The return value of ThreeOverTwo() is being used to abort every
	function that it is called from.  (It is called before calls to 
	IncreaseSpace()).  Should it check to make sure the calculation does 
	not overflow ?? -- akozar, 20130812
 */
int ThreeOverTwo(long *p_x) {
	long y;
	
	y = ((*p_x) * 3L) / 2L;
	*p_x = y;
	return(OK);
	}


int CheckEmergency(void) {
	if((stop(0,"CheckEmergency") != OK) || EmergencyExit) {
	//	BPPrintMessage(0,odError,"Out of memory. Save your work and exit...");
		return(NO);
		}
	return(OK);
	}

int DoSystem(void) {
	return(OK);
	}
