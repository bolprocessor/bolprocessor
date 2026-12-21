// CsoundScoreMake.c (BP3) 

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

// Comments "// note N (microtonality)" in this file refer to the numbered notes of the technical description of this algorithm: https://bolprocessor.org/tech-analysis-of-microtonality/s


#ifndef _H_BP3
#include "-BP3.h"
#endif

#include "-BP3decl.h"
// Comments "// note N (real-time Csound)" in this file refer to the numbered notes of the technical description of real-time Csound: https://bolprocessor.org/tech-analysis-of-real-time-csound/
 
int trace_cs_scoremake = 0;

static double PitchbendRangeCents(int ins,int chan) {
	// 2026-11-18 Range (cents) of the pitchbend: that of the Csound instrument, otherwise the one set by _pitchrange() on the channel, with which _pitchbend() values in cents were converted (see SetVariation()). 0 means raw values - by Claude
	if((*p_CsInstrument)[ins].pitchbendrange > 0.) return((double) (*p_CsInstrument)[ins].pitchbendrange);
	if(chan >= 0 && chan < MAXCHAN && PitchbendRange[chan + 1] > 0) return((double) PitchbendRange[chan + 1]);
	return(0.);
	}

int CscoreWrite(Milliseconds cut_the_end,Rect* p_graphrect,int leftoffset,int topoffset,int hrect,int minkey,int maxkey,int strikeagain,int onoffline,double beta,Milliseconds time_ms,int iline,int key,int velocity,int chan,int instrument,int j,int nseq,int kcurrentinstance,PerfParameters ****pp_currentparams,int scale,int blockkey) {
	// j is the sound-object prototype
	// onoffline = LINE  -- copy Csound score line from object-prototype
	// onoffline = ON -- start a Csound process as a NoteOn has been encountered
	// onoffline = OFF -- terminate Csound process as a NoteOff has been encountered, and
	//    write Csound score line

	int i,jj,k,c,ins,index,part,assigned,paramindex,paramnameindex,this_instrument,iarg,ip,ipitch,iargmax,octave,changedpitch,overflow,comeback,pitchclass,result,maxparam,argtable,pitch_format,line_format,iarg_line,i_scale,mode;
	char line[MAXLIN],line2[MAXLIN];
	long imax,pivloc,trbeg,starttime;
	double time,x,xx,cents_base,cents_add1,cents_add2,deltakey,dur,**scorearg,alpha1,alpha2,startvalue,endvalue,ratio,oldtime_on;
	double pitchbend_end;
	double pros_cents1,pros_cents2,pros_vol,pros_range,pb_base;
	int prosody;
	PerfParameters **perf;
	ParameterStatus **params,**paramscopy;
	Handle h;
	CsoundParam **instrparamlist; 
	Milliseconds timeon,timeoff;

	scorearg = NULL;
	params = NULL;
	
	result = ABORT; 
	cents_base = cents_add1 = cents_add2 = 0.;

	if(chan < 0 || chan >= MAXCHAN) {
		BPPrintMessage(0,odError,"=> Err. CscoreWrite(ZERO,). chan < 0 || chan >= MAXCHAN");
		chan = 0;
		}
		
	perf = (*pp_currentparams)[nseq]; 

	// 2026-11-12 The assignment of a part to an instrument takes precedence over that of the MIDI channel - fixed by Claude
	part = 0;
	if(kcurrentinstance >= 0) part = (*p_Instance)[kcurrentinstance].part;
	assigned = CsoundInstrumentForChannelAndPart(chan + 1,part);

	if(trace_cs_scoremake)
		BPPrintMessage(0,odInfo,"instrument = %d, chan = %d\n",instrument,chan);

	mode = -1;
	if(iline >= 0 && j > 0 && j < Jbol) {
		mode = (*p_CsoundInstrumentMode)[j];
		if(mode > 0) instrument = (*p_CsoundInstr)[j];
		else if(mode == LOCAL_CS) instrument = (*((*pp_CsoundScore)[j]))[iline].instrument;
		else if(instrument <= 0) {
			if(assigned > 0) instrument = assigned; // 2026-11-12 Part or channel assignment - fixed by Claude
			else instrument = 1;
			}
		}

	if(trace_cs_scoremake)
		BPPrintMessage(0,odInfo,"\n@@@ Running CscoreWrite for iline = %d channel = %d instrument = %d k = %d, j = %d, onoffline = %d, mode = %d\n",iline,chan,instrument,kcurrentinstance,j,onoffline,mode);

	if(onoffline == LINE) {
		if(j >= Jbol) {
			my_sprintf(Message,"=> Err. CscoreWrite(ZERO,). j >= Jbol, j = %ld\n",(long)j);
			BPPrintMessage(0,odInfo,Message);
			goto SORTIR;
			} 
		if(iline < 0 || (iline >= (*p_CsoundSize)[j])) {
			my_sprintf(Message,"=> Err. CscoreWrite(ZERO,). iline < 0 || iline >= (*p_CsoundSize)[j] iline = %ld\n",(long)iline);
			BPPrintMessage(0,odInfo,Message);
			goto SORTIR;
			}
		dur = (*((*pp_CsoundScore)[j]))[iline].duration * beta - (double) cut_the_end;
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"CsoundScore[%d][%d] duration = %.2f\n",j,iline,dur);
		key = 0;
		}
	else {
		if(key < 0 || key >= MAXKEY) {
			my_sprintf(Message,"=> Err. CscoreWrite(ZERO,). Incorrect key = %ld\n",(long)key);
			BPPrintMessage(0,odInfo,Message);
			goto SORTIR;
			}
		}

	if(Jinstr < 2) {
		ins = 0;
		if((*p_CsInstrumentIndex)[ins] == -1) {
			// 2026-11-18 No '-cs' file: the instrument of _ins() is that of the default orchestra "0-default.orc".
			// Lines of the Csound scores of sound-objects still use instrument 1.
			if(onoffline != LINE && instrument > 0) index = instrument;
			else index = 1;
			}
		else index = (*p_CsInstrumentIndex)[ins];
		}
	else {
		if(onoffline == LINE) {
			index = instrument;
			}
		else {
			if(instrument > 0) index = instrument;
			else if(j < Jbol && (*p_CsoundInstrumentMode)[j] >= 0) index = (*p_CsoundInstrumentMode)[j];
			else if(assigned >= 0) index = assigned; // 2026-11-12 Part or channel assignment - fixed by Claude
			else index = 0;
			}
		for(ins = 0; ins < Jinstr; ins++) {
			if((*p_CsInstrumentIndex)[ins] == index) break;
			}
		if(index == 0 || ins >= Jinstr) {
			ins = 0; index = 1;
			}
		}

	instrparamlist = (*p_CsInstrument)[ins].paramlist;

	time = ((double) time_ms) / 1000.;

	if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"Pclock = %ld Qclock = %ld, t = %ld, time = %.3f, onoffline = %d, ins = %d, index = instrument = %d\n",(long)Pclock,(long)Qclock,(long)time_ms,time,onoffline,ins,index);

	comeback = FALSE;
	maxparam = (*p_Instance)[kcurrentinstance].contparameters.number;
	(*((*pp_currentparams)[nseq]))->numberparams = maxparam;

	if(onoffline == ON) {
		if((*perf)->level[key] > 0) {
		// Here we're in trouble because of two consecutive NoteOn's
		// The solution will be to use the 'sequence' information
			if(strikeagain) {
				comeback = TRUE;
				onoffline = OFF;
				goto SETOFF;
				}
			else {
				(*perf)->level[key]++;
				result = OK;
				goto SORTIR;
				}
			}

	SETON:
		(*perf)->level[key]++;
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"key = %d level = %d\n",key,(*perf)->level[key]);
		(*perf)->starttime[key] = time;
		(*perf)->velocity[key] = velocity;
		(*perf)->beta[key] = beta;
		
		if((paramscopy = (ParameterStatus**)
			GiveSpace((Size)(maxparam * sizeof(ParameterStatus)))) == NULL) {
			BPPrintMessage(0,odError,"Err. GiveSpace in CscoreWrite(ZERO,). maxparam = %ld\n",(long)maxparam);
			goto SORTIR;
			}
		for(i = 0; i < maxparam; i++) (*paramscopy)[i] = (*((*perf)->params))[i];
		(*perf)->startparams[key] = paramscopy;
		result = OK;
	//	BPPrintMessage(0,odInfo,"Start CscoreWrite(ZERO,). maxparam = %ld\n",(long)maxparam);
		goto SORTIR;
		}

	if(onoffline == OFF && (*perf)->level[key] < 0) {
		BPPrintMessage(0,odError,"=> Err. CscoreWrite(ZERO,). (*perf)->level[key] < 0 : %ld for key = %ld\n",(long)(*perf)->level[key],(long)key);
		// (*perf)->level[key] = 1;
		result = OK; // $$$ TEMP
		goto SORTIR;
		}

	if(onoffline != LINE && (--((*perf)->level[key])) > 0) {
		result = OK;
		goto SORTIR;
		}

	SETOFF:
	// Prepare Csound score line

	if(onoffline != LINE) {
		params = (*perf)->startparams[key];
	//	BPPrintMessage(0,odInfo,"§§§ !LINE params[5].imax = %d, key = %d, maxparam = %d\n",(*params)[5].imax,key,maxparam);
		}
	else {
		params = (*perf)->params;
	//	BPPrintMessage(0,odInfo,"§§§ LINE params[5].imax = %d\n",(*params)[5].imax);
		}

	if(params == NULL) {
	//	BPPrintMessage(0,odError,"=> Err. CscoreWrite(ZERO,). params == NULL\n");
		result = OK;
		goto SORTIR;
		}

	iargmax = (*p_CsInstrument)[ins].iargmax;
	if(iargmax < 4) {
		BPPrintMessage(0,odError,"=> Err. CscoreWrite(ZERO,). iargmax < 4");
		iargmax = 4;
		}

	if((scorearg=(double**) GiveSpace((Size)((iargmax + 1) * sizeof(double)))) == NULL)
		goto SORTIR;
		
	for(iarg = 0; iarg <= iargmax; iarg++) (*scorearg)[iarg] = 0.;

	if(onoffline == LINE) {
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"@@+ iline = %d\n",iline);
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"@@@ ins = %d, iargmax = %d, nbparameters = %d\n",ins,iargmax,(*((*pp_CsoundScore)[j]))[iline].nbparameters);
		}

	ratio = 0.001;
			
	if(onoffline != LINE) {
		(*scorearg)[2] = (*perf)->starttime[key];
		(*scorearg)[3] = time - (*scorearg)[2];
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"onoffline != LINE, key = %d, starttime = %.3f, time = %ld, scorearg[2] = %.3f, scorearg[3] = %.3f, iargmax = %d\n",key,(*perf)->starttime[key],(long)time,(*scorearg)[2],(*scorearg)[3],iargmax);
		}
	else {
		(*scorearg)[2] = time;
		(*scorearg)[3] = dur * ratio;
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"onoffline == LINE, scorearg[2] = %.3f, scorearg[3] = %.3f, number arguments = %d, iargmax = %d\n",(long)(*scorearg)[2],(long)(*scorearg)[3],(*((*pp_CsoundScore)[j]))[iline].nbparameters,iargmax);
		for(iarg=4; iarg < (4+(*((*pp_CsoundScore)[j]))[iline].nbparameters) && iarg <= iargmax; iarg++) {
			(*scorearg)[iarg] = (*((*((*pp_CsoundScore)[j]))[iline].h_param))[iarg-4];
		//	if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"iarg = %d, scorearg = %.2f\n",iarg,(*scorearg)[iarg]);
			}
		}

	iarg = ipitch = (*p_CsPitchIndex)[ins];
	pitchclass = -1;

	if(iarg > 0) {
		pitch_format = (*p_CsPitchFormat)[ins];
//		if((pitch_format == OPPC || pitch_format == OPD) && (A4freq != 440. || C4key != 60) pitch_format = CPS;
		if(onoffline == LINE) {
			x = (*scorearg)[iarg];
			line_format = pitch_format;
			// 2026-11-27 With a '-sc' file, the score line of a sound-object was written for the instrument of the same index in the '-cs' file loaded before: its pitch is read in the format and at the argument of that instrument (ObjectCsPitchFormat[], set in LoadInputFiles()) - fixed by Claude
			if(SuperColliderResource && instrument > 0 && instrument < MAXINSTRUMENTS && ObjectCsPitchFormat[instrument] >= 0) {
				line_format = ObjectCsPitchFormat[instrument];
				iarg_line = ObjectCsPitchIndex[instrument];
				if(iarg_line >= 4 && iarg_line < 4 + (*((*pp_CsoundScore)[j]))[iline].nbparameters && iarg_line <= iargmax) x = (*scorearg)[iarg_line];
				}
			switch(line_format) {
				case OPPC:
					octave = MyInt(x);
					pitchclass = MyInt(100. * (x - octave));
					deltakey = C4key - 60 + 12. * (octave - 3.) + pitchclass;
					if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"### OPPC x = %.2f, deltakey = %.2f, pitchclass = %d\n",x,deltakey,pitchclass);
					break;
				case OPD:
					deltakey = C4key - 60 + (x - 3.) * 12.;
					if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"### OPD x = %.2f, deltakey = %.2f\n",x,deltakey);
					break;
				case CPS:
					deltakey = (C4key + 9.) + 12. * (log(x/A4freq) / log(2.));
					if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"### deltakey = %.2f, x = %.2f\n",deltakey,x);
					break;
				}
		//	key = MyInt(deltakey);
			key = (int)lround(deltakey);
			deltakey -= key;
			cents_base = 100. * deltakey;
			if(j < Jbol) {
				if((*p_OkTransp)[j] && (*perf)->transposefirst)
					TransposeKey(&key,(*perf)->transpose);
				if((*p_OkMap)[j])
					key = ExpandKey(key,(*perf)->xpandkey,(*perf)->xpandval);
				if((*p_OkTransp)[j] && (!(*perf)->transposefirst))
					TransposeKey(&key,(*perf)->transpose);
				if((*p_OkMap)[j])
					key = MapThisKey(key,0.,(*p_Instance)[kcurrentinstance].mapmode,
								&((*p_Instance)[kcurrentinstance].map0),
								&((*p_Instance)[kcurrentinstance].map1));

				}
			}
		else deltakey = 0.;
		pitchclass = modulo(key,12);
		octave = (key - pitchclass) / 12 + 3;
		if(trace_cs_scoremake && (*params)[IPITCHBEND].active)
			BPPrintMessage(0,odInfo,"• (*params)[IPITCHBEND] is active, ins = %d range = %d, index = %d\n",(int)ins,(int)(*p_CsInstrument)[ins].pitchbendrange,(*p_CsPitchBendStartIndex)[ins]);
	//	if((*p_CsPitchBendStartIndex)[ins] != -1 && (*params)[IPITCHBEND].active && (*p_CsInstrument)[ins].pitchbendrange > 0.) { // 2025-10-27
		// 2026-11-18 The range set by _pitchrange() is used if the instrument has none (see PitchbendRangeCents()) - fixed by Claude
		if(PitchbendRangeCents(ins,chan) > 0. && (*params)[IPITCHBEND].active) { 
			startvalue = (*params)[IPITCHBEND].startvalue;
			endvalue = (*params)[IPITCHBEND].endvalue;
			imax = (*params)[IPITCHBEND].imax;
			if(trace_cs_scoremake) 
				BPPrintMessage(0,odInfo,"• pitchbend startvalue = %d, endvalue = %d\n",(int)startvalue,(int)endvalue);
			if((*params)[IPITCHBEND].mode != FIXMAPMODE) {
				if((*params)[IPITCHBEND].dur <= 0.) {
					BPPrintMessage(0,odError,"=> Err. CsScoreWrite(). (*params)[IPITCHBEND].dur <= 0");
					goto SORTIR;
					}
				alpha1 = (((*scorearg)[2] / ratio) - (*params)[IPITCHBEND].starttime)
					/ (*params)[IPITCHBEND].dur;
				}
			else alpha1 = 0.;
			if(alpha1 > -0.01 && alpha1 < 1.01)
				x = GetTableValue(alpha1,imax,(*params)[IPITCHBEND].point,startvalue,endvalue);
			else x = startvalue;
			cents_add1 = (x - DEFTPITCHBEND) * PitchbendRangeCents(ins,chan) / DEFTPITCHBEND;
			if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"cents_add1 = %.2f, cents_base = %.2f, alpha1 = %.2f\n",cents_add1,cents_base,alpha1);
			}
		else cents_add1 = 0.;
		if(scale <= 0) i_scale = 0;
		if(NumberScales > 0 && scale >= 0) {
			// BPPrintMessage(0,odInfo,"The scale = %d\n",scale);
			if(scale == -1) {
				i_scale = 1;
				if(trace_scale) BPPrintMessage(0,odInfo,"Default scale will be used\n");
				}
			else {
				i_scale = FindScale(scale);
				}
			// note 4 (microtonality)
			if(i_scale > 0 && i_scale <= NumberScales) { 
			//	BPPrintMessage(0,odInfo,"blockkey = %d\n",blockkey);
				// 2026-11-18 As in CPS format below, the pitchbend changes the frequency only if the instrument has no pitchbend argument, otherwise it was applied twice - fixed by Claude
				x = GetPitchWithScale(i_scale,kcurrentinstance,key,((*p_CsPitchBendStartIndex)[ins] < 0) ? cents_add1 : 0.,blockkey);
				if(x == Infpos) return(ABORT);
				pitch_format = IGNORER;
				// 2026-11-18: the note is that of the scale, so its deviation from equal temperament is not displayed in the comment of the score line. Only a pitchbend is displayed, as "-> ..." - by Claude
				cents_base = 0.;
				}
			}
		// 2026-11-20 Real-time SuperCollider: the pitch is sent as a frequency in Hz (argument "freq" of the SynthDef)
		if((SuperColliderRT || OSCRT) && pitch_format != IGNORER) pitch_format = CPS; // 2026-11-21 Also for real-time OSC
		switch(pitch_format) {
			case OPPC:
				x = octave + ((double) pitchclass) / 100.;
				break;
			case OPD:
				x = ((double)key + deltakey) / 12. + 3.;
				break;
			case CPS:
				if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"&&& cents_add1 = %.2f\n",cents_add1);
				x = A4freq * exp((((double)key + deltakey) - ((double)C4key + 9.)) / 12. * log(2.));
				if((*p_CsPitchBendStartIndex)[ins] < 0) {
					x = x * exp((cents_add1 / 1200.) * log(2.));
					}
				break;
			case IGNORER: break;
			}
		(*scorearg)[iarg] = x;
		}

	// 2026-12-20 Prosody of spoken objects (Prosody.c): volume multiplied, pitchbend moved by the cents of the intonation - by Claude
	prosody = FALSE; pros_vol = 1.; pros_cents1 = pros_cents2 = 0.; pros_range = 0.; pb_base = DEFTPITCHBEND;
	if(onoffline == LINE && j > 1 && j < Jbol && (*p_Spoken)[j])
		prosody = ProsodyLine(kcurrentinstance,time_ms,1000. * (*scorearg)[3],&pros_cents1,&pros_cents2,&pros_vol);
	if(prosody) {
		pros_range = PitchbendRangeCents(ins,chan);
		if((*p_CsPitchBendStartIndex)[ins] <= 0 || pros_range <= 0. || !(*p_CsInstrument)[ins].rPitchBend.islogx) {
			ProsodyNoBend();
			pros_range = 0.;
			}
		}

	iarg = (*p_CsPitchBendStartIndex)[ins];
	if(iarg > 0) {
		if((*params)[IPITCHBEND].active) {
			startvalue = (*params)[IPITCHBEND].startvalue;
			endvalue = (*params)[IPITCHBEND].endvalue;
			imax = (*params)[IPITCHBEND].imax;
			if((*params)[IPITCHBEND].mode != FIXMAPMODE) {
				if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"(pitchbend mode is not FIXMAPMODE)\n");
				if((*params)[IPITCHBEND].dur <= 0.) {
					BPPrintMessage(0,odError,"=> Err. CsScoreWrite(). (*params)[IPITCHBEND].dur <= 0");
					goto SORTIR;
					}
				alpha1 = (((*scorearg)[2] / ratio) - (*params)[IPITCHBEND].starttime)
					/ (*params)[IPITCHBEND].dur;
				alpha2 = ((((*scorearg)[2] + (*scorearg)[3]) / ratio) - (*params)[IPITCHBEND].starttime)
					/ (*params)[IPITCHBEND].dur;
				}
			else {
				alpha1 = alpha2 = 0.;
				if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"(pitchbend mode is FIXMAPMODE)\n");
				}
			if(alpha1 > -0.1 && alpha1 < 1.1) {
				x = GetTableValue(alpha1,imax,(*params)[IPITCHBEND].point,startvalue,endvalue);
				}
			else x = startvalue;
			}
		else x = DEFTPITCHBEND;
		pitchbend_end = x;	// Raw pitchbend, used for the comment if no end value is calculated
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"&&& PITCHBEND start iarg = %d, (*scorearg)[iarg] = %.2f, x = %.2f, startvalue = %.2f\n",iarg,(*scorearg)[iarg],x,startvalue);
		if(onoffline == LINE) {
			if((*p_CsInstrument)[ins].rPitchBend.islogx)
				x = (*scorearg)[iarg] + x - DEFTPITCHBEND;
			else x = (*scorearg)[iarg] * x;
			}
		pb_base = x;
		if(prosody && pros_range > 0.) {
			x += pros_cents1 * DEFTPITCHBEND / pros_range;
			if(x < 0.) x = 0.;
			if(x > 16383.) x = 16383.;
			}
		x = Remap(x,ins,IPITCHBEND,&overflow);
		if(overflow) goto SORTIR;
		
		if((*params)[IPITCHBEND].active && imax > ZERO && (*params)[IPITCHBEND].mode == CONTINUOUS
				&& (argtable=(*p_CsInstrument)[ins].pitchbendtable) > -1) {
			if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"@@@ Calling MakeCsoundFunctionTable() for IPITCHBEND, ins = %d, CsPitchBendStartIndex = %d, CsPitchBendEndIndex = %d\n",ins,(*p_CsPitchBendStartIndex)[ins],(*p_CsPitchBendEndIndex)[ins]);
			if(MakeCsoundFunctionTable(onoffline,scorearg,alpha1,alpha2,imax,
					(*params)[IPITCHBEND].point,ins,IPITCHBEND,-1,
					(*p_CsPitchBendStartIndex)[ins],(*p_CsPitchBendEndIndex)[ins]) == OK)
				(*scorearg)[argtable] = FunctionTable;
			else
				(*scorearg)[argtable] = 0;
			}
		(*scorearg)[iarg] = x;
		}
		
	iarg = (*p_CsPitchBendEndIndex)[ins];
	if(iarg > 0) {	// (*p_CsPitchBendStartIndex)[ins] was also > 0, therefore alpha2 is known
		if((*params)[IPITCHBEND].active && (*params)[IPITCHBEND].mode == CONTINUOUS) {
			if(alpha2 > -0.1 && alpha2 < 1.1) {
				x = GetTableValue(alpha2,imax,(*params)[IPITCHBEND].point,startvalue,endvalue);
				pitchbend_end = x;
				if(onoffline == LINE) x = (*scorearg)[iarg] + x - DEFTPITCHBEND;
				pb_base = x;
				if(prosody && pros_range > 0.) {
					x += pros_cents2 * DEFTPITCHBEND / pros_range;
					if(x < 0.) x = 0.;
					if(x > 16383.) x = 16383.;
					}
				x = Remap(x,ins,IPITCHBEND,&overflow);
				if(overflow) goto SORTIR;
				}
			}
		else if(prosody && pros_range > 0.) {
			// The end of the line gets the intonation at its end, with the pitchbend of its start
			x = pb_base + pros_cents2 * DEFTPITCHBEND / pros_range;
			if(x < 0.) x = 0.;
			if(x > 16383.) x = 16383.;
			x = Remap(x,ins,IPITCHBEND,&overflow);
			if(overflow) goto SORTIR;
			}
		(*scorearg)[iarg] = x;
		// 2026-11-08: the comment shows cents, calculated like cents_add1 from the raw pitchbend.
		// Previously "cents_add2 = x" displayed the remapped value, which is only in cents if the instrument's pitchbend fields are in cents (e.g. 15564 instead of 180 cents for an instrument whose pitchbend fields range 0..16383) - fixed by Claude
		cents_add2 = (pitchbend_end - DEFTPITCHBEND) * PitchbendRangeCents(ins,chan) / DEFTPITCHBEND;
		}
	else cents_add2 = 0.;

	iarg = (*p_CsVolumeStartIndex)[ins];
//	BPPrintMessage(0,odInfo,"&&& iarg = %d, ins = %d, active = %d\n",iarg,ins,(*params)[IVOLUME].active);
	if(iarg > 0) {
		if((*params)[IVOLUME].active) {
			startvalue = (*params)[IVOLUME].startvalue;
			endvalue = (*params)[IVOLUME].endvalue;
			imax = (*params)[IVOLUME].imax;
			if((*params)[IVOLUME].mode != FIXMAPMODE) {
				alpha1 = (((*scorearg)[2] / ratio) - (*params)[IVOLUME].starttime)
					/ (*params)[IVOLUME].dur;
				alpha2 = ((((*scorearg)[2] + (*scorearg)[3]) / ratio) - (*params)[IVOLUME].starttime)
					/ (*params)[IVOLUME].dur;
				}
			else alpha1 = alpha2 = 0.;
			if(alpha1 > -0.1 && alpha1 < 1.1)
				x = GetTableValue(alpha1,imax,(*params)[IVOLUME].point,startvalue,endvalue);
			else x = startvalue;
		//	BPPrintMessage(0,odInfo,"--1 x = %.2f, alpha1 = %.2f, alpha2 = %.2f, startvalue = %.2f, endvalue = %.2f, DeftVolume = %d\n",x,alpha1,alpha2,startvalue,endvalue,DeftVolume);
			}
		else x = DeftVolume;
	//	BPPrintMessage(0,odInfo,"++1 x = %.2f (*scorearg)[2] %.3f, DeftVolume = %d, alpha1 = %.2f, alpha2 = %.2f\n",x,(*scorearg)[2],DeftVolume,alpha1,alpha2);
		// 2026-11-10: the volume of the event in the object's score is combined with the volume of the performance
		// like pitchbend: added on a logarithmic scale, multiplied on a linear scale. It was added on all scales,
		// giving 62 + 112.45 - 90 = 84.45 instead of 62 * 112.45 / 90 = 77.47 - fixed by Claude
		if(onoffline == LINE) x = CombineVolume((*scorearg)[iarg],x,ins);
		if(prosody) x *= pros_vol;
		x = Remap(x,ins,IVOLUME,&overflow);
	//	BPPrintMessage(0,odInfo,"--- x = %.2f @ %.3f\n",x,(*scorearg)[2]);
		if(overflow) goto SORTIR;
		// BPPrintMessage(0,odInfo,"++2 x = %.2f @ %.3f\n",x,(*scorearg)[2]);
		if((*params)[IVOLUME].active && imax > ZERO && (*params)[IVOLUME].mode == CONTINUOUS
				&& (argtable=(*p_CsInstrument)[ins].volumetable) > -1) {
		//	BPPrintMessage(0,odInfo,"@@@ Calling MakeCsoundFunctionTable() for IVOLUME\n");
			if(MakeCsoundFunctionTable(onoffline,scorearg,alpha1,alpha2,imax,
					(*params)[IVOLUME].point,ins,IVOLUME,-1,(*p_CsVolumeStartIndex)[ins],
					(*p_CsVolumeEndIndex)[ins]) == OK) {
			//	BPPrintMessage(0,odInfo,"@@@ End calling, argtable = %d\n",argtable);
				(*scorearg)[argtable] = FunctionTable;
				}
			else
				(*scorearg)[argtable] = 0;
			}
		(*scorearg)[iarg] = x;
		}
		
	iarg = (*p_CsVolumeEndIndex)[ins];
	if(iarg > 0) {
		if((*params)[IVOLUME].active && (*params)[IVOLUME].mode == CONTINUOUS) {
			if(alpha2 > -0.1 && alpha2 < 1.1) {
				x = GetTableValue(alpha2,imax,(*params)[IVOLUME].point,startvalue,endvalue);
				if(onoffline == LINE) x = CombineVolume((*scorearg)[iarg],x,ins);
				if(prosody) x *= pros_vol;
				x = Remap(x,ins,IVOLUME,&overflow);
				if(overflow) goto SORTIR;
				}
			}
		(*scorearg)[iarg] = x;
		}

	iarg = (*p_CsPressureStartIndex)[ins];
	if(iarg > 0) {
		if((*params)[IPRESSURE].active) {
			startvalue = (*params)[IPRESSURE].startvalue;
			endvalue = (*params)[IPRESSURE].endvalue;
			imax = (*params)[IPRESSURE].imax;
			if((*params)[IPRESSURE].mode != FIXMAPMODE) {
				alpha1 = (((*scorearg)[2] / ratio) - (*params)[IPRESSURE].starttime)
					/ (*params)[IPRESSURE].dur;
				alpha2 = ((((*scorearg)[2] + (*scorearg)[3]) / ratio) - (*params)[IPRESSURE].starttime)
					/ (*params)[IPRESSURE].dur;
				}
			else alpha1 = alpha2 = 0.;
		/*	if(alpha1 <= -0.01 || alpha1 >= 1.01 || alpha2 <= -0.01 || alpha2 >= 1.01 || alpha2 < alpha1)
				alpha1 = alpha2 = -1.; */
			if(alpha1 > -0.1 && alpha1 < 1.1)
				x = GetTableValue(alpha1,imax,(*params)[IPRESSURE].point,startvalue,endvalue);
			else x = startvalue;
			}
		else x = DEFTPRESSURE;
		if(onoffline == LINE) x = (*scorearg)[iarg] + x - DEFTPRESSURE;
		x = Remap(x,ins,IPRESSURE,&overflow);
		if(overflow) goto SORTIR;
		if((*params)[IPRESSURE].active && imax > ZERO && (*params)[IPRESSURE].mode == CONTINUOUS
				&& (argtable=(*p_CsInstrument)[ins].pressuretable) > -1) {
			// BPPrintMessage(0,odInfo,"@@@ Calling MakeCsoundFunctionTable() for IPRESSURE\n");
			if(MakeCsoundFunctionTable(onoffline,scorearg,alpha1,alpha2,imax,
					(*params)[IPRESSURE].point,ins,IPRESSURE,-1,(*p_CsPressureStartIndex)[ins],(*p_CsPressureEndIndex)[ins]) == OK)
				(*scorearg)[argtable] = FunctionTable;
			else
				(*scorearg)[argtable] = 0;
			}
		(*scorearg)[iarg] = x;
		}
		
	iarg = (*p_CsPressureEndIndex)[ins];
	if(iarg > 0) {
		if((*params)[IPRESSURE].active && (*params)[IPRESSURE].mode == CONTINUOUS) {
			if(alpha2 > -0.1 && alpha2 < 1.1) {
				x = GetTableValue(alpha2,imax,(*params)[IPRESSURE].point,startvalue,endvalue);
				if(onoffline == LINE) x = (*scorearg)[iarg] + x - DEFTPRESSURE;
				x = Remap(x,ins,IPRESSURE,&overflow);
				if(overflow) goto SORTIR;
				}
			}
		(*scorearg)[iarg] = x;
		}

	iarg = (*p_CsModulationStartIndex)[ins];
	if(iarg > 0) {
		if((*params)[IMODULATION].active) {
			startvalue = (*params)[IMODULATION].startvalue;
			endvalue = (*params)[IMODULATION].endvalue;
			imax = (*params)[IMODULATION].imax;
			if((*params)[IMODULATION].mode != FIXMAPMODE) {
				alpha1 = (((*scorearg)[2] / ratio) - (*params)[IMODULATION].starttime)
					/ (*params)[IMODULATION].dur;
				alpha2 = ((((*scorearg)[2] + (*scorearg)[3]) / ratio) - (*params)[IMODULATION].starttime)
					/ (*params)[IMODULATION].dur;
				}
			else alpha1 = alpha2 = 0.;
		/*	if(alpha1 <= -0.01 || alpha1 >= 1.01 || alpha2 <= -0.01 || alpha2 >= 1.01 || alpha2 < alpha1)
				alpha1 = alpha2 = -1.; */
			if(alpha1 > -0.1 && alpha1 < 1.1)
				x = GetTableValue(alpha1,imax,(*params)[IMODULATION].point,startvalue,endvalue);
			else x = startvalue;
			}
		else x = DEFTMODULATION;
		if(onoffline == LINE) x = (*scorearg)[iarg] + x - DEFTMODULATION;
		x = Remap(x,ins,IMODULATION,&overflow);
		if(overflow) goto SORTIR;
		if((*params)[IMODULATION].active && imax > ZERO && (*params)[IMODULATION].mode == CONTINUOUS
				&& (argtable=(*p_CsInstrument)[ins].modulationtable) > -1) {
			// BPPrintMessage(0,odInfo,"@@@ Calling MakeCsoundFunctionTable() for IMODULATION\n");
			if(MakeCsoundFunctionTable(onoffline,scorearg,alpha1,alpha2,imax,
					(*params)[IMODULATION].point,ins,IMODULATION,-1,(*p_CsModulationStartIndex)[ins],(*p_CsModulationEndIndex)[ins]) == OK)
				(*scorearg)[argtable] = FunctionTable;
			else
				(*scorearg)[argtable] = 0;
			}
		(*scorearg)[iarg] = x;
		}
		
	iarg = (*p_CsModulationEndIndex)[ins];
	if(iarg > 0) {
		if((*params)[IMODULATION].active && (*params)[IMODULATION].mode == CONTINUOUS) {
			if(alpha2 > -0.1 && alpha2 < 1.1) {
				x = GetTableValue(alpha2,imax,(*params)[IMODULATION].point,
					startvalue,endvalue);
				if(onoffline == LINE) x = (*scorearg)[iarg] + x - DEFTMODULATION;
				x = Remap(x,ins,IMODULATION,&overflow);
				if(overflow) goto SORTIR;
				}
			}
		(*scorearg)[iarg] = x;
		}

	iarg = (*p_CsPanoramicStartIndex)[ins];
	if(iarg > 0) {
		if((*params)[IPANORAMIC].active) {
			startvalue = (*params)[IPANORAMIC].startvalue;
			endvalue = (*params)[IPANORAMIC].endvalue;
			imax = (*params)[IPANORAMIC].imax;
			if((*params)[IPANORAMIC].mode != FIXMAPMODE) {
				alpha1 = (((*scorearg)[2] / ratio) - (*params)[IPANORAMIC].starttime)
					/ (*params)[IPANORAMIC].dur;
				alpha2 = ((((*scorearg)[2] + (*scorearg)[3]) / ratio) - (*params)[IPANORAMIC].starttime)
					/ (*params)[IPANORAMIC].dur;
				}
			else alpha1 = alpha2 = 0.;
	/*		if(alpha1 <= -0.01 || alpha1 >= 1.01 || alpha2 <= -0.01 || alpha2 >= 1.01 || alpha2 < alpha1)
				alpha1 = alpha2 = -1.; */
			if(alpha1 > -0.1 && alpha1 < 1.0)
				x = GetTableValue(alpha1,imax,(*params)[IPANORAMIC].point,startvalue,endvalue);
			else x = startvalue;
			}
		else x = DeftPanoramic;
		if(onoffline == LINE) x = (*scorearg)[iarg] + x - DeftPanoramic;
		x = Remap(x,ins,IPANORAMIC,&overflow);
		if(overflow) goto SORTIR;
		if((*params)[IPANORAMIC].active && imax > ZERO && (*params)[IPANORAMIC].mode == CONTINUOUS
				&& (argtable=(*p_CsInstrument)[ins].panoramictable) > -1) {
			//	BPPrintMessage(0,odInfo,"@@@ Calling MakeCsoundFunctionTable() for IPANORAMIC\n");
			if(MakeCsoundFunctionTable(onoffline,scorearg,alpha1,alpha2,imax,
					(*params)[IPANORAMIC].point,ins,IPANORAMIC,-1,(*p_CsPanoramicStartIndex)[ins],(*p_CsPanoramicEndIndex)[ins]) == OK)
				(*scorearg)[argtable] = FunctionTable;
			else
				(*scorearg)[argtable] = 0;
			}
		(*scorearg)[iarg] = x;
		}
		
	iarg = (*p_CsPanoramicEndIndex)[ins];
	if(iarg > 0) {
		if((*params)[IPANORAMIC].active && (*params)[IPANORAMIC].mode == CONTINUOUS) {
			if(alpha2 > -0.1 && alpha2 < 1.1) {
				x = GetTableValue(alpha2,imax,(*params)[IPANORAMIC].point,
					startvalue,endvalue);
				if(onoffline == LINE) x = (*scorearg)[iarg] + x - DeftPanoramic;
				x = Remap(x,ins,IPANORAMIC,&overflow);
				if(overflow) goto SORTIR;
				}
			}
		(*scorearg)[iarg] = x;
		}

	if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"@@ ins = %d, ipmax = %d, numberparams = %d\n",ins,(*p_CsInstrument)[ins].ipmax,(*perf)->numberparams);

	if((*p_CsInstrument)[ins].ipmax > 0 && (*perf)->numberparams > 0) {
		if((*perf)->params == NULL) {
			BPPrintMessage(0,odError,"=> Err. CscoreWrite(ZERO,). (*perf)->params == NULL");
			goto WRITECSCORELINE;
			}
		if(instrparamlist == NULL) {
			BPPrintMessage(0,odError,"=> Err. CscoreWrite(ZERO,). instrparamlist == NULL");
			goto WRITECSCORELINE;
			}

	//	for(i = 0; i < (*p_CsInstrument)[ins].ipmax; i++) {
		for(i = 0; i < MaxParameters; i++) {
			// Scan all additional parameters
			paramindex = i + 1 + IPANORAMIC;
			ip = ParamIndexToIp[paramindex];
			if(ip < 0) continue;
			paramnameindex = ParamIndexToParamNameIndex(paramindex);
			if(trace_cs_scoremake)
				BPPrintMessage(0,odInfo,"& i = %d, paramindex = %d, paramnameindex = %d\n",i,paramindex,paramnameindex);
			if(paramnameindex < 0) continue;
			this_instrument = ParamNameIndexToInstrument[paramnameindex];
			if(InstrumentIndex(this_instrument) != ins) continue;
			iarg = (*instrparamlist)[ip].startindex;
			if(iarg < 0) continue;
			if(trace_cs_scoremake)
				BPPrintMessage(0,odInfo,"&& i = %d, paramindex = %d, ip = %d, ipmax = %d, iarg = %d, nseq = %d, kcurrentinstance = %d, key = %d, ins = %d,  name = « %s », numberparams = %d, paramnameindex = %d\n",i,paramindex,ip,(*p_CsInstrument)[ins].ipmax,iarg,nseq,kcurrentinstance,(j - 16384),ins,*((*p_StringConstant)[paramnameindex]),(*perf)->numberparams,paramnameindex);
			//	BPPrintMessage(0,odInfo,"&& i = %d, paramindex = %d, ip = %d, ipmax = %d, iarg = %d, nseq = %d, kcurrentinstance = %d, key = %d, ins = %d, numberparams = %d\n",i,paramindex,ip,(*p_CsInstrument)[ins].ipmax,iarg,nseq,kcurrentinstance,(j - 16384),ins,(*perf)->numberparams);
			// BPPrintMessage(0,odInfo,"paramindex = %d, (*perf)->numberparams = %d\n",paramindex,(*perf)->numberparams);
			if(paramindex >= (*perf)->numberparams) continue;
		//	BPPrintMessage(0,odInfo,"@ (*params)[%d].active = %d\n",paramindex,(int)(*params)[paramindex].active);
			if((*params)[paramindex].active) {
				startvalue = (*params)[paramindex].startvalue;
				endvalue = (*params)[paramindex].endvalue;
				imax = (*params)[paramindex].imax;
				if((*params)[paramindex].mode != FIXMAPMODE) {
					alpha1 = (((*scorearg)[2] / ratio) - (*params)[paramindex].starttime)
						/ (*params)[paramindex].dur;
					alpha2 = ((((*scorearg)[2] + (*scorearg)[3]) / ratio)
						- (*params)[paramindex].starttime) / (*params)[paramindex].dur;
					}
				else alpha1 = alpha2 = 0.;
		/*		if(alpha1 <= -0.01 || alpha1 >= 1.01 || alpha2 <= -0.01 || alpha2 >= 1.01 || alpha2 < alpha1)
					alpha1 = alpha2 = -1.; */
				if(alpha1 > -0.1 && alpha1 < 1.1)
					x = GetTableValue(alpha1,imax,(*params)[paramindex].point,startvalue,
						endvalue);
				else x = startvalue;
				if(trace_cs_scoremake) 
					BPPrintMessage(0,odInfo,"startvalue = %.2f, endvalue = %.2f, imax = %ld, mode = %d, alpha1 = %.2f, alpha2 = %.2f, x = %.2f, ins = %d\n",(*params)[paramindex].startvalue,(*params)[paramindex].endvalue,imax,(*params)[paramindex].mode,alpha1,alpha2,x,ins);
				}
			else x = (*instrparamlist)[ip].defaultvalue;
			if(onoffline == LINE) {
				switch((*instrparamlist)[ip].combinationtype) {
					case MULT:
						if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"MULT iarg = %d, x = %.3f, (*scorearg)[iarg] = %.3f, (*instrparamlist)[ip].defaultvalue = %.3f\n",iarg,x,(*scorearg)[iarg],(*instrparamlist)[ip].defaultvalue);
						x = x * (*scorearg)[iarg] / (*instrparamlist)[ip].defaultvalue;
						break;
					case ADD:
						if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"ADD paramindex = %d, iarg = %d, x = %.3f, (*scorearg)[iarg] = %.3f, (*instrparamlist)[ip].defaultvalue = %.3f\n",paramindex,iarg,x,(*scorearg)[iarg],(*instrparamlist)[ip].defaultvalue);
						x = x + (*scorearg)[iarg] - (*instrparamlist)[ip].defaultvalue;
						break;
					default:
						break;
					}
				}
			if((*params)[paramindex].active && imax > ZERO
					&& (*params)[paramindex].mode == CONTINUOUS
					&& (argtable=(*instrparamlist)[ip].table) > -1) {
			//	BPPrintMessage(0,odInfo,"@@@ @@@ Calling MakeCsoundFunctionTable() for paramindex = %d, ip =  %d\n",paramindex,ip);
				if(MakeCsoundFunctionTable(onoffline,scorearg,alpha1,alpha2,imax,
						(*params)[paramindex].point,ins,paramindex,ip,(*instrparamlist)[ip].startindex,(*instrparamlist)[ip].endindex) == OK)
					(*scorearg)[argtable] = FunctionTable;
				else
					(*scorearg)[argtable] = 0;
				}
			(*scorearg)[iarg] = x;
			
			iarg = (*instrparamlist)[ip].endindex;
			if(iarg < 0) continue;

			// 2026-11-10: the value of the score is also combined with the default value if the parameter is inactive,
			// as for the start value. Otherwise the default value replaced the end value of the score - fixed by Claude
			if((*params)[paramindex].active) {
				if(alpha2 > -0.1 && alpha2 < 1.1)
					x = GetTableValue(alpha2,imax,(*params)[paramindex].point,startvalue,
						endvalue);
				else x = endvalue;
				}
			else x = (*instrparamlist)[ip].defaultvalue;
			if(onoffline == LINE) {
				switch((*instrparamlist)[ip].combinationtype) {
					case MULT:
						if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"MULT iarg = %ld, x = %.3f, (*scorearg)[iarg] = %.3f, (*instrparamlist)[ip].defaultvalue = %.3f\n",(long)iarg,x,(*scorearg)[iarg],(*instrparamlist)[ip].defaultvalue);
						x = x * (*scorearg)[iarg] / (*instrparamlist)[ip].defaultvalue;
						break;
					case ADD:
						if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"ADD paramindex = %d, iarg = %ld, x = %.3f, (*scorearg)[iarg] = %.3f, (*instrparamlist)[ip].defaultvalue = %.3f\n",paramindex,(long)iarg,x,(*scorearg)[iarg],(*instrparamlist)[ip].defaultvalue);
						x = x + (*scorearg)[iarg] - (*instrparamlist)[ip].defaultvalue;
						break;
					default:
						break;
					}
				}
			(*scorearg)[iarg] = x;
			}
		}

	iarg = (*p_CsAttackVelocityIndex)[ins];
	if(iarg > 0 && onoffline != LINE) (*scorearg)[iarg] = (*perf)->velocity[key];
		
	iarg = (*p_CsReleaseVelocityIndex)[ins];
	if(iarg > 0 && onoffline != LINE) (*scorearg)[iarg] = velocity;

	iarg = (*p_CsDilationRatioIndex)[ins];
	if(iarg > 0) {
		if(onoffline == LINE) (*scorearg)[iarg] = beta;
		else (*scorearg)[iarg] = (*perf)->beta[key];
		}
		
WRITECSCORELINE:

	// First send this note to pianoroll
	if(ShowPianoRoll) {
		timeon = (Milliseconds) 1000 * (*scorearg)[2];
		timeoff = (Milliseconds) 1000 * ((*scorearg)[2] + (*scorearg)[3]);
			
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"key = %d, chan = %d, timeon = %ld, timeoff = %ld, minkey = %d maxkey = %d\n",key,chan,(long)timeon,(long)timeoff,minkey,maxkey);
		// 2026-11-18 The note is drawn from its pitchbend at the start to that at the end, as displayed in the comment of the score line. Variations described by tables are ignored - by Claude
		DrawPianoNote("csound",key,chan,timeon,timeoff,leftoffset,topoffset,hrect,minkey,maxkey,p_graphrect,
			cents_add1,((*p_CsPitchBendEndIndex)[ins] > 0) ? cents_add2 : cents_add1);
	//	BPPrintMessage(1,odInfo," key #%d draw_line(%d,%d) p_r->left = %d\n",key,timeon,timeoff,p_graphrect->left);
		}

	if(!OutCsound) {
		result = OK;
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"going out because !OutCsound)\n");
		goto SORTIR;
		}

	// note 22 (real-time Csound)
	// Real-time Csound with MIDI running: notes of duration 0, such as out-time notes <<C0>> used for synchronisation,
	// are also sent to MIDI as silent notes (velocity 0) at their date
	if(CsoundRT && rtMIDI && onoffline != LINE && fabs((*scorearg)[3]) < 0.0005) CsRTMidiNote(key,chan,kcurrentinstance,(*scorearg)[2]);

	// 2026-11-21 Real-time OSC sends the MIDI key, channel and velocity of the note, which the score line does not contain
	if(OSCRT) CsRTNoteInfo((onoffline != LINE) ? key : -1,chan,(onoffline != LINE) ? (*perf)->velocity[key] : velocity);

	// Now to the score
	my_sprintf(line,"i%ld ",(long)index);
	if(!ConvertMIDItoCsound) NoReturnWriteToFile(line,CsRefNum);
	strcpy(Message,line);
	my_sprintf(line2,"iarg = 1 line = %s\n",line);
	if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"- %s",line2);

	for(iarg=2; iarg <= iargmax; iarg++) {
		if(iarg != ipitch || pitch_format == IGNORER || pitch_format == CPS || pitch_format == OPD) {
			my_sprintf(line,"%.3f ",(*scorearg)[iarg]);
			}
		else
			my_sprintf(line,"%.2f ",(*scorearg)[iarg]);
		if(!ConvertMIDItoCsound) NoReturnWriteToFile(line,CsRefNum);
		strcat(Message,line);
	
		my_sprintf(line2,"iarg = %ld -> %s\n",(long)iarg,line);
		if(trace_cs_scoremake) BPPrintMessage(0,odInfo,line2);
		}
	if(pitchclass >= 0) {
		strcpy(line,"; ");
		// 2026-11-29 A line of the Csound score of a sound-object starts its comment with the name of the object, e.g. "; wave: C4" - by Claude
		if(onoffline == LINE && j > 1 && j < Jbol && (*p_Bol)[j] != NULL) {
			my_sprintf(LineBuff,"%.100s: ",*((*p_Bol)[j]));
			strcat(line,LineBuff);
			}
		PrintThisNote(i_scale,key,0,-1,LineBuff);
		strcat(line,LineBuff); {
			// 2026-11-08: values are rounded to the nearest cent instead of truncated, so that 149.99 and 150.006 both display 150.
			// The start of the pitchbend is displayed if the end is not zero (e.g. "-> 0 to -50"), and the end is displayed
			// whenever the instrument has an end field, including 0 (e.g. "-> + 49 to 0") - fixed by Claude
			int cb = (int) lround(cents_base), c1 = (int) lround(cents_add1), c2 = (int) lround(cents_add2);
			int hasend = ((*p_CsPitchBendEndIndex)[ins] > 0);
			strcpy(LineBuff,"");
			if(cb > 0) my_sprintf(LineBuff," + %d",cb);
			if(cb < 0) my_sprintf(LineBuff," %d",cb);
			strcat(line,LineBuff);
			strcpy(LineBuff,"");
			if(c1 != 0 || (hasend && c2 != 0)) {
				if(c1 > 0) my_sprintf(LineBuff," -> + %d",c1);
				else my_sprintf(LineBuff," -> %d",c1);
				strcat(line,LineBuff);
				strcpy(LineBuff,"");
				if(hasend) {
					if(c2 > 0) my_sprintf(LineBuff," to + %d",c2);
					else my_sprintf(LineBuff," to %d",c2);
					}
				}
			strcat(LineBuff," cents");
			if(cb != 0 || c1 != 0 || (hasend && c2 != 0)) strcat(line,LineBuff);
			}
		strcat(Message,line);
		}
	else line[0] = '\0';
	if(ConvertMIDItoCsound) Println(wPrototype7,Message);
	else {
		WriteToFile(NO,CsoundFileFormat,line,CsRefNum);
		// End of the last note, for the final "e" statement (see CSOUND_SECTIONS in -BP3.h)
		if((*scorearg)[3] >= 0. && ((*scorearg)[2] + (*scorearg)[3]) > CsScoreEnd)
			CsScoreEnd = (*scorearg)[2] + (*scorearg)[3];
		}
	result = OK;
	if(trace_cs_scoremake) BPPrintMessage(0,odInfo,"line = %s\n",line);
	strcpy(Message,"");
SORTIR:
	MyDisposeHandle((Handle*)&scorearg);
	if(result == OK && onoffline == OFF) {
		MyDisposeHandle((Handle*)&params);
		// This had been created while onoffline == ON
		}

	if(result == OK && comeback) {
		comeback = FALSE;
		goto SETON;
		}
	return(result);
	}

int ParamIndexToParamNameIndex(int paramindex) {
	int paramnameindex,maxparam;
	maxparam = (MyGetHandleSize((Handle)p_StringConstant) / sizeof(char**));
	for(paramnameindex = 0; paramnameindex < maxparam; paramnameindex++) {
		if(paramindex == ParamNameIndexToParameter[paramnameindex]) return paramnameindex;
		}
	return(-1);
	}


double CombineVolume(double scorevolume,double x,int ins) {
	// Combine the volume 'scorevolume' of an event in a sound-object's Csound score with the volume 'x' of the performance
	// Added on a logarithmic scale, multiplied on a linear scale, as pitchbend in CscoreWrite() (2026-11-10) - fixed by Claude
	if((*p_CsInstrument)[ins].rVolume.islogx || DeftVolume <= 0)
		return(scorevolume + x - DeftVolume);
	return(scorevolume * x / DeftVolume);
	}
