// ProduceItems.c (BP3)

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
// Comments "// note N (real-time Csound)" in this file refer to the numbered notes of the technical description of real-time Csound: https://bolprocessor.org/tech-analysis-of-real-time-csound/

int trace_produce_all = 0;

int ProduceItems(int w,int repeat,int template,tokenbyte ***pp_start) {
	tokenbyte **p_buff,***pp_buff,**p_a,***pp_a;
	int i,ifunc,j,ch,splitmem,r,undefined,datamode,weightloss,hastabs,maxsounds,check,changed;
	long endofselection,size,lengthA,ichunk;
	UInt64 time_end_compute;
	unsigned long ilimit,pos_init,endprocess;
	tokenbyte *startcopy = NULL;
	long startlength = 0L;
	int toldnothing = FALSE;

	ComputeOn++;
	if(MaxConsoleTime > 0L) BPPrintMessage(1,odInfo,"Maximum computation time allowed = %ld seconds\n",MaxConsoleTime);
	if(Improvize && ItemNumber == 0 && !WriteMIDIfile) {
		BPPrintMessage(1,odInfo,"\n👉 Most of the messages will be discarded during the improvisation\n");
		// note 15 (real-time Csound)
		if(!rtMIDI && (!CsoundRT || CsRTDumpName != NULL)) BPPrintMessage(1,odInfo,"Only %ld items will be produced.\n",MaxItemsProduce);
		}

	if(CheckEmergency() != OK) return(ABORT);

	if(((SetTimeOn || PrintOn || SoundOn || SelectOn) && !repeat)
						|| CompileOn || GraphicOn || PolyOn) return(RESUME);

	if(AllItems && TraceDetail) {
		TraceProduce = TRUE; TraceDetail = FALSE;
		BPPrintMessage(1,odInfo,"Detailed trace is not possible when producing all items\n");
		}

	if(CompileCheck() != OK) {
		Improvize = FALSE;
		if(FirstGrammar) BPPrintMessage(0,odError,"=> Compilation failed\n");
		return(MISSED);
		}

	if(!template && CheckLoadedPrototypes() != OK) return(MISSED);

	STARTFROMSCRATCH:
	if(MaxConsoleTime > 0L)
			time_end_compute = getClockTime() + ((UInt64) MaxConsoleTime * 1000000);
	else time_end_compute = 0L;

	p_a = NULL; pp_a = &p_a;
	pp_buff = &p_buff; p_buff = NULL;
	r = OK;

	// if(ShowGraphic) CreateImageFile(-1.);
	if(Panic) return ABORT;

	trace_header(FALSE);

	SaidTooComplex = ShownBufferSize = FALSE;
	if(ResetControllers) {
		// These values will force the production of messages before the first object
		for(ch=0; ch < MAXCHAN; ch++) {
			(*p_Oldvalue)[ch].volume = -1;
			(*p_Oldvalue)[ch].panoramic = -1;
			(*p_Oldvalue)[ch].pressure = -1;
			(*p_Oldvalue)[ch].pitchbend = -1.;
			(*p_Oldvalue)[ch].modulation = -1;
			}
		ResetRememberedParameters(); // 2026-11-12 - fixed by Claude
		}
	// if(!PlaySelectionOn && ResetControllers) ResetMIDIControllers(YES,YES,NO);
	if(!PlaySelectionOn && p_InitScriptLine != NULL) { // 2026-12-05 All instructions of INIT: (ExecInitScript()) - by Claude
		if(ExecInitScript(INIT_SETTINGS) != OK) {
			r = MISSED; goto QUIT;
			}
		}
	SetSelect(GetTextLength(wTrace),GetTextLength(wTrace),TEH[wTrace]);
	ifunc = weightloss = FALSE;
	splitmem = SplitTimeObjects;

	undefined = FALSE;
	for(j=1; j <= Jvar; j++) {
		if(((*p_VarStatus)[j] & 2) && !((*p_VarStatus)[j] & 1) && !((*p_VarStatus)[j] & 4)) {
			undefined = TRUE; break;
			}
		}
	if(!OutBPdata && undefined && !repeat && !IgnoreUndefinedVariables) {
		BPPrintMessage(0,odError,"\n=> Undefined variable(s) found and ignored:\n=> ");
		for(j = 1, i = 0; j <= Jvar; j++) {
			if(((*p_VarStatus)[j] & 2) && !((*p_VarStatus)[j] & 1)
										&& !((*p_VarStatus)[j] & 4))  {
				if(i > 0) BPPrintMessage(0,odError,", ");
				my_sprintf(Message,"%s",*((*p_Var)[j]));
				BPPrintMessage(0,odError,Message);
				i++;
				}
			}
		BPPrintMessage(0,odError,"\n");
		}
	PedalOrigin = -1;
	if(Jflag > 0) for(i=1; i <= Jflag; i++) (*p_Flag)[i] = ZERO;
	MaxDeriv = MAXDERIV;
	if(pp_start != NULL) pp_a = pp_start;
	else if(CreateBuffer(pp_a) != OK)  {
		r = MISSED; goto QUIT;
		}
	// if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed start MakeComputeSpace = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	if(MakeComputeSpace(MaxDeriv) != OK) {
		r = MISSED; goto QUIT;
		}
	/* if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed end MakeComputeSpace = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	if(!ResetWeights && !NeverResetWeights && Varweight && !JustCompiled) {
		if((r=Answer("Reset rule weights to initial values",'N')) == OK) {
			Varweight = ResetRuleWeights(&Gram,0);
			}
		if(r == NO && (r=Answer("OK to never reset rule weights",'Y')) == OK) {
			NeverResetWeights = TRUE;
			}
		if(r == ABORT) goto QUIT;
		} */
	JustCompiled = FALSE;

	maxsounds = Jbol + Jpatt;
	// BPPrintMessage(0,odInfo,"Jbol = %ld, Jpatt = %ld\n",(long)Jbol,(long)Jpatt);
	ResizeObjectSpace(FALSE,maxsounds,0);

	r = OK;
	StartCount();
	SetSelect(GetTextLength(wTrace),GetTextLength(wTrace),TEH[wTrace]);
	LimTimeSet = LimCompute = FALSE;
	TimeMax = MAXTIME;
	MaxComputeTime = ZERO;
	Nplay = 1; SynchroSignal = OFF;
	if(!PlaySelectionOn && InitThere == 1) FirstTime = TRUE;
	else FirstTime = FALSE;
	if(!PlaySelectionOn && DisplayItems && !template) BPActivateWindow(SLOW,OutputWindow);

	if(!PlaySelectionOn && (AllItems || template)) {
		ProduceAll(&Gram,pp_a,template);
		goto QUIT;
		}
	if(pp_start == NULL && IsEmpty(w)) {
		if(w == wStartString) {
			SetSelect(ZERO,GetTextLength(wStartString),TEH[wStartString]);
			TextDelete(wStartString);
			Print(wStartString,"S\n");
			}
		else goto QUIT;
		}

	MAKE:
	if(!Improvize || ShowMessages) ShowMessage(TRUE,wMessage,"\nProducing item(s)...");
	BufferSize = DeftBufferSize;
	ProduceStackIndex = DisplayStackIndex = SkipFlag = FALSE;
	/* if(!PlaySelectionOn && UseTimeLimit) {
		LimTimeSet = LimCompute = TRUE;
		} */
	if(!PlaySelectionOn && Improvize) {
		if(DeriveFurther && Varweight) weightloss = TRUE;
		}
	if((PlaySelectionOn || ResetWeights) && Varweight) {
		if(ResetRuleWeights(&Gram,0) == ABORT) { // rule.w = rule.weight
			if(CompileCheck() != OK) goto QUIT;
			}
		weightloss = TRUE;
		}
	if((PlaySelectionOn || ResetFlags) && Jflag > 0)
		for(i=1; i <= Jflag; i++) (*p_Flag)[i] = ZERO;
	if(!PlaySelectionOn && DisplayProduce) {
		SetSelect(GetTextLength(wTrace),GetTextLength(wTrace),TEH[wTrace]);
		Print(wTrace,"\n");
		}
	if(Improvize) {
		// note 15 (real-time Csound)
		// 2026-11-27: with a MIDI file, a Csound score or an event list, ItemNumber is incremented by MakeSound() once the item is played, so the production stops when it reaches MaxItemsProduce. Before, one more item was produced and written to the output text, then not played by MakeSound() (11 lines for 10 items in -gr.WoodblockRhythms) - fixed by Claude
		if(!rtMIDI && (!CsoundRT || CsRTDumpName != NULL) && (MaxItemsProduce > 0) && (ItemNumber > MaxItemsProduce
				|| ((WriteMIDIfile || OutCsound || EventListOn) && ItemNumber >= MaxItemsProduce))) {
	//		BPPrintMessage(1,odInfo,"👉 %ld items have been produced. We stop improvizing...\n",(long)(ItemNumber - 1L));
			if(ItemNumber == MaxItemsProduce) BPPrintMessage(1,odInfo,"👉 %ld items have been produced\n",(long)ItemNumber);
			Improvize =  FALSE;
			r = ABORT;
			goto QUIT;
			}
		if(rtMIDI) {
			if(ItemNumber >= MaxItemsGraphic) {
				if(ShowObjectGraph || ShowPianoRoll) BPPrintMessage(1,odInfo,"👉 Stopped producing graphics after %ld items.\n",(ItemNumber));
				ShowPianoRoll = ShowObjectGraph = FALSE;
				// Do not reset ShowGraphic so that the last image will be finalised
				}
			if((r=ListenToEvents()) == ABORT) {
				Improvize = FALSE;
				BPPrintMessage(1,odInfo,"%ld items have been produced.\n",(long)ItemNumber);
				BPPrintMessage(1,odInfo,"Production has been canceled by user.\n");
				goto QUIT;
				}
			}
		}
	if((r = stop(1,"ProduceItems")) != OK) {
		goto QUIT;
		}
	if(pp_start != NULL) goto DOIT;
	if(!PlaySelectionOn && DeriveFurther) {
		if(!Improvize && DisplayItems) {
			if((SelectionToBuffer(FALSE,FALSE,OutputWindow,pp_buff,&endofselection,PROD) != OK)
					|| (CopyBuf(pp_buff,pp_a) == ABORT)) {
				MyDisposeHandle((Handle*)pp_buff);
				goto QUIT;
				}
			MyDisposeHandle((Handle*)pp_buff);
			ShowMessage(TRUE,wMessage,"Deriving same item further...");
			}  // Item is already in buffer if Improvize or not displayed
		}
	else {
		if(SelectSomething(w) != OK) {
			// Default start string is "S"
			i = 0; r = OK;
			(**(pp_a))[i++] = T0; (**(pp_a))[i++] = (tokenbyte) 10;
			(**(pp_a))[i++] = (tokenbyte) TEND;
			(**(pp_a))[i++] = (tokenbyte) TEND;
			}
		else {
			if((r=SelectionToBuffer(FALSE,FALSE,w,pp_buff,&endofselection,PROD)) == OK) {
				r = (CopyBuf(pp_buff,pp_a) > ZERO);
				}
			MyDisposeHandle((Handle*)pp_buff);
			}
		if(r != OK) goto QUIT;
		}

	DOIT:
	DataOrigin = GetTextLength(OutputWindow);
	if(!PlaySelectionOn) SetSelect(DataOrigin,DataOrigin,TEH[OutputWindow]);
	lengthA = LengthOf(pp_a);
	if(lengthA < 1) {
		if(!DeriveFurther || PlaySelectionOn)
			BPPrintMessage(0,odError,"=> Empty start string. Can't produce anything");
		else
			BPPrintMessage(0,odError,"=> Item is empty. Can't derive further");
		goto QUIT;
		}
	Final = FALSE;
	Prod = 1.;
	Step = 0;
	if(!PlaySelectionOn && !Improvize && ShowItem(FALSE,pp_a,repeat,PROD,FALSE) == ABORT) goto QUIT;
	if(pp_start == NULL) LastComputeWindow = w;

	// BPPrintMessage(0,odError,"OK OK!\n");
	// 2026-12-03 In improvisation, a copy of the start string tells whether a rule was applied
	free(startcopy); startcopy = NULL;
	if(!PlaySelectionOn && Improvize && pp_start == NULL) {
		startlength = LengthOf(pp_a);
		if((startcopy = (tokenbyte*) malloc((size_t)(startlength + 1) * sizeof(tokenbyte))) != NULL)
			memcpy(startcopy,*(*pp_a),(size_t) startlength * sizeof(tokenbyte));
		}

	// HERE WE DO IT ///////////////////////////////////////////////////////////
	if((((r=Compute(pp_a,1,Gram.number_gram,&lengthA,&repeat,time_end_compute)) != OK) && !SkipFlag) || r == EXIT) goto QUIT;
	////////////////////////////////////////////////////////////////////////////

	if(startcopy != NULL && !ChangedGrammar && !ChangedSettings && LengthOf(pp_a) == startlength
			&& memcmp(startcopy,*(*pp_a),(size_t) startlength * sizeof(tokenbyte)) == 0) {
		// 2026-12-03 No rule could be applied (e.g. all rule weights have been used up, as in -gr.tryCsound with '<1-1>'),
		// so the next items would be the same. With a MIDI file, a Csound score or an event list, an item that is not played
		// is not counted (2026-11-27), so the production went on forever writing 'S'. In real time, a rule may become
		// applicable again (weight controlled by a MIDI controller, grammar changed in live coding): production waits - fixed by Claude
		if(rtMIDI || (CsoundRT && CsRTDumpName == NULL)) {
			if(!toldnothing) BPPrintMessage(1,odInfo,"👉 No rule can be applied: waiting for a change\n");
			toldnothing = TRUE;
			if((r = WaitABit(100L)) != OK) goto QUIT;
			if(rtMIDI && (r = MIDIflush(FALSE,FALSE)) != OK) goto QUIT;
			if(ChangedGrammar || ChangedSettings) {
				ChangedGrammar = ChangedSettings = FALSE;
				Tcurr = LastTime / Time_res;
				eventCount = 0L;
				toldnothing = FALSE;
				goto STARTFROMSCRATCH;
				}
			// MIDIflush() checks live coding only while it has events to send
			changed = (LiveSettings && ReloadSettings() == OK);
			if(LiveGrammar && LiveGrammarWaiting() > 0 && ReloadGrammar()) {
				if((r = CompileLiveGrammar()) == ABORT || r == EXIT) goto QUIT;
				changed = TRUE;
				}
			if(changed) {
				r = OK;
				SyncChange = toldnothing = FALSE;
				Tcurr = LastTime / Time_res;
				goto STARTFROMSCRATCH;
				}
			goto MAKE;
			}
		BPPrintMessage(1,odInfo,"👉 No rule can be applied: production stops\n");
		Improvize = FALSE;
		r = OK;
		goto QUIT;
		}
	toldnothing = FALSE;

	// if(ShowGraphic) BPPrintMessage(0,odInfo, "After computing we'll try graphics\n");
	if(!ShowGraphic && !PlaySelectionOn && !Improvize && DisplayItems)
		BPActivateWindow(QUICK,OutputWindow);
	Final = TRUE;
	ResetDone = ifunc = FALSE;
	OkShowExpand = FALSE;
	SplitTimeObjects = splitmem;
	if(!PlaySelectionOn && Improvize) {
		if(!WriteMIDIfile && !rtMIDI && !OutCsound && !EventListOn) {
			ItemNumber++;
			if((MaxItemsProduce > 0) && ItemNumber > MaxItemsProduce) {
				if(!OutBPdata) BPPrintMessage(1,odInfo,"👉 %ld items have been produced\n",(long)(ItemNumber - 1L));
				ShowPianoRoll = ShowObjectGraph = FALSE;
				// Do not reset ShowGraphic so that the last image will be finalised
				Improvize = FALSE;
				r = OK;
				goto QUIT;
				}
			}
		else if(rtMIDI && !WriteMIDIfile && !OutCsound && !EventListOn) ItemNumber++;
		else if(UseEachSub && !rtMIDI && (!CsoundRT || CsRTDumpName != NULL) && (MaxItemsProduce > 0) && ItemNumber >= MaxItemsProduce) {
			// 2026-12-30 The strings played after each substitution (see ComputeInGram()) have reached the limit: the final one would be written without being played - by Claude
			goto MAKE; // It stops there
			}
		
		if(SkipFlag) goto MAKE;
		if(!PlaySelectionOn && DisplayItems) {
			if(NumberCharsData < MAXCHARDATA) {
				datamode = DisplayMode(pp_a,&ifunc,&hastabs);
				if(!ExpandExpressions) hastabs = FALSE; // 2026-11-13 BP data output is expanded only with the "Expand expressions" setting (or the EXPAND buttons of the Data page)
				// BPPrintMessage(1,odInfo,"@@ Display? OutputWindow = %d, datamode = %d, hastabs = %d\n",OutputWindow,datamode,hastabs);
				SeparateItems();
				if((r=PrintWorkString(datamode && hastabs,OutputWindow,hastabs,ifunc,pp_a)) != OK) goto QUIT;
				// BPPrintMessage(1,odInfo,"@@@ Display? OutputWindow = %d, datamode = %d, hastabs = %d\n",OutputWindow,datamode,hastabs); $$$$
				Print(OutputWindow,"\n");
				if(SplitLines && outPtr == NULL) Print(OutputWindow,"\n");
				NumberCharsData += 20;
				}
			}
		if(rtMIDI || OutCsound || WriteMIDIfile || OutBPdata || EventListOn) {
		//	BPPrintMessage(1,odInfo,"@ PlayBuffer() 1\n");
		//	Print(OutputWindow,"####\n");
			if((r = PlayBuffer(pp_a,NO)) == ABORT || r == EXIT) goto QUIT;
			}
		if(LiveGrammar && !ChangedGrammar && !ChangedSettings && LiveGrammarWaiting() == 2) {
			// 2026-12-03 Synchronised change in live coding: the grammar is loaded once the item has been played,
			// and production restarts with it after the events of this item still waiting in the stack - fixed by Claude
			if(ReloadGrammar()) {
				if((r = CompileLiveGrammar()) == ABORT || r == EXIT) goto QUIT;
				r = OK;
				SyncChange = FALSE;
				Tcurr = LastTime / Time_res;
				goto STARTFROMSCRATCH;
				}
			}
		if(ChangedGrammar || ChangedSettings) {
		//	if(TraceLive && ChangedGrammar) BPPrintMessage(1,odInfo,"Changed grammar\n");
			ChangedGrammar = ChangedSettings = FALSE;
			Tcurr = LastTime / Time_res;
			eventCount = 0L;
			goto STARTFROMSCRATCH;
			}
		goto MAKE;
		}
/*  if(OutBPdata && NeedZouleb > 0) {  // Deleted 2028-08-27
		unsigned long ix = ZERO;
		int level = 0;
		BPPrintMessage(1,odInfo,"=> 👉 Applying serial tools to modify order of sequence(s) in Compute()\n");
		ichunk = ilimit = pos_init = ZERO;
		endprocess = ZERO;
		r = Zouleb(pp_a,&pos_init,0,0,FALSE,0,Infpos,NOSEED,&ilimit,&endprocess,FALSE);
		if(r != OK && r != STOP) goto QUIT;
		DeleteSerialTools(pp_a);
		if(TraceProduce && !TraceDetail) {
			Print(wTrace,"\nResult = ");
			if((r=PrintWorkString(FALSE,wTrace,FALSE,FALSE,pp_a)) != OK) return(r);
			}
		NeedZouleb = 0;
		} */
	if(!StepProduce && !TraceProduce && !PlaySelectionOn
		&& ((r=ShowItem(FALSE,pp_a,repeat,PROD,FALSE)) == ABORT || r == EXIT)) {
		BPPrintMessage(0,odError, "=> Failed in ShowItem()\n");
		goto QUIT;
		}
	// BPPrintMessage(0,odInfo, "DisplayItems = %d\n",DisplayItems);
	if(!PlaySelectionOn && DisplayItems) {
		// BPPrintMessage(1,odInfo,"@@ Display\n");
		if(NumberCharsData < MAXCHARDATA) {
			SetSelect(DataOrigin,DataOrigin,TEH[OutputWindow]);
			datamode = DisplayMode(pp_a,&ifunc,&hastabs);
			if(!ExpandExpressions) hastabs = FALSE; // 2026-11-13 BP data output is expanded only with the "Expand expressions" setting (or the EXPAND buttons of the Data page)
		//	BPPrintMessage(0,odInfo, "\nBol Processor score:\n");
			SeparateItems();
			if((r=PrintWorkString(datamode && hastabs,OutputWindow,hastabs,ifunc,pp_a)) != OK) goto QUIT;
			Print(OutputWindow,"\n");
			if(SplitLines && outPtr == NULL) Print(OutputWindow,"\n");
			DataEnd = GetTextLength(OutputWindow);
			SetSelect(DataOrigin,DataEnd,TEH[OutputWindow]);
			NumberCharsData += 20;
		//	if(Improvize) ShowMessages = FALSE;
			}
		}
	// BPPrintMessage(1,odInfo,"@ PlayBuffer() ?\n");
	if(ShowGraphic || rtMIDI || OutCsound || WriteMIDIfile || OutBPdata || EventListOn) {
	//	BPPrintMessage(1,odInfo,"@@ PlayBuffer()\n");
		r = PlayBuffer(pp_a,NO);
		if(r == RESUME) goto MAKE;
		goto QUIT;
		}
	r = OK;

	QUIT:
	free(startcopy);
	ComputeOn--;

	// if(ResetControllers) ResetMIDIControllers(NO,NO,YES);
	ResetMIDIfile();
	// if(ResetMIDI(TRUE) == EXIT) r = EXIT;
	// if(ResetControllers) ResetMIDIControllers(YES,NO,YES);
	PedalOrigin = -1;
	MyDisposeHandle((Handle*)pp_a);
	// ReleaseComputeSpace();
	return(r);
	}


int ResetRuleWeights(t_gram* p_gram,int mode) {
	int igram,irul;
	t_rule rule;

	Varweight = FALSE;
	// if(p_gram->p_subgram == NULL || p_gram->number_gram < 1 || !CompiledGr) return(FALSE);
	if(p_gram->p_subgram == NULL || p_gram->number_gram < 1) return(FALSE);
	for(igram=1; igram <= p_gram->number_gram; igram++) {
		for(irul=1; irul <= (*(p_gram->p_subgram))[igram].number_rule; irul++) {
			rule = (*((*(p_gram->p_subgram))[igram].p_rule))[irul];
			if((rule.p_leftarg == NULL) || (rule.p_rightarg == NULL)) continue;
			switch(mode) {
				case 0:	// Producing or analyzing items
					(*((*(p_gram->p_subgram))[igram].p_rule))[irul].w = rule.weight;
			//		printf("igram = %d irul = %d weight = %d\n",igram,irul,rule.weight);
					break;
				case 1:	// Reset before learning weights
					(*((*(p_gram->p_subgram))[igram].p_rule))[irul].w = 0;
					break;
				case 2:	// Copy learned weights
					(*((*(p_gram->p_subgram))[igram].p_rule))[irul].weight = rule.w;
					break;
				case 3:	// Add learned weights
					(*((*(p_gram->p_subgram))[igram].p_rule))[irul].weight += rule.w;
					break;
				}	
			if(!Varweight && (rule.incweight != 0)) Varweight = TRUE;
			if(!Flagthere && (rule.p_leftflag != NULL || rule.p_rightflag != NULL))
				Flagthere = TRUE;
			}
		}
	ResetDone = TRUE;
	return(Varweight);
	}

int AnalyzeSelection(int learn) {
	int i,r,templates,all,dif,result,gap;
	tokenbyte **p_a,***pp_a;
	char c,*q,*sl,**p_line,remark[MAXLIN];
	long origin,neworigin,end,pos,posmax;
	char the_slashes[] = "//";
	sl = the_slashes;

	if(!CompiledGr) return(MISSED);
	// BPActivateWindow(SLOW,wData);
	p_a = NULL; pp_a = &p_a;
	TextGetSelection(&origin, &end, TEH[wData]);
	// SetSelect(GetTextLength(wTrace),GetTextLength(wTrace),TEH[wTrace]);
	if(end <= origin) {
		if(ScriptExecOn) Print(wTrace,"\n*** Can't analyze.  No item selected...\n");
		BPPrintMessage(0,odError,"=> Can't analyze. No item selected...");
		return(MISSED);
		}

	pos = ZERO; all = NO;
	p_line = NULL;
	templates = NO;
	posmax = GetTextLength(wGrammar);
	while(posmax > 0 && GetTextChar(wGrammar,posmax-1) == '\r') posmax--;
	while(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) == OK) {
		if((*p_line)[0] == '\0') continue;
		if(Mystrcmp(p_line,"TEMPLATES:") == 0) {
		//	BPPrintMessage(1,odInfo,"Template(s) found, position %ld\n",pos);
			BPPrintMessage(1,odInfo,"Template(s) found\n");
			Gram.hasTEMP = templates = TRUE;
			break;
			}
		}
	if(templates) {
		all = AllTemplates;
		if(all) BPPrintMessage(1,odInfo,"👉 We will try all templates, as per your settings\n");
		else BPPrintMessage(1,odInfo,"👉 We will stop after the first successful parsing, as per your settings\n");
		}
	else BPPrintMessage(1,odInfo,"👉 No template found\n");
	MyDisposeHandle((Handle*)&p_line);
	SetSelect(GetTextLength(wTrace),GetTextLength(wTrace),TEH[wTrace]);
	MaxDeriv = MAXDERIV;

	if(MakeComputeSpace(MaxDeriv) != OK) return(MISSED);
	neworigin = origin;

	// Skip headers
	p_line = NULL;
	while(ReadLine(NO,YES,wData,&origin,end,&p_line,&gap) == OK) {
		if((*p_line)[0] == '\0') goto NEXTLINE;
		if(Match(TRUE,p_line,&sl,2)) continue; // Skip "//"
		for(i=0; i < WMAX; i++) {
			if(FilePrefix[i][0] == '\0') continue;
			q = &(FilePrefix[i][0]);
			if(Match(TRUE,p_line,&q,4)) {
				neworigin = origin; goto NEXTLINE;
				}
			}
	NEXTLINE: ;
		}

	trace_header(learn);

	origin = neworigin;
	r = OK; p_line = NULL;
	while(origin < end) {
		r = OK;
	//	BPPrintMessage(1,odInfo,"@ origin = %ld\n",origin);
		while(MySpace(c=GetTextChar(wData,origin)) || c == '\r' || c == '\n') {
			origin++;
			if(origin >= end) goto END;
			}
		neworigin = origin;
		// We'll read lines separated by two linefeeds
		int two_linefeeds = TRUE;
		if(ReadLine(two_linefeeds,YES,wData,&neworigin,end,&p_line,&i) != OK)
			goto END;
		GetInitialRemark(p_line,remark);
		// BPPrintMessage(1,odInfo,"@ origin = %ld, neworigin = %ld, end = %ld\n",origin,neworigin,end);
		SetSelect(origin,(neworigin - 1L),TEH[wData]);
		neworigin = origin;
		if((r = SelectionToBuffer(FALSE,TRUE,wData,pp_a,&neworigin,(int)ANAL)) != OK) {
			MyDisposeHandle((Handle*)pp_a);
			BPPrintMessage(0,odInfo,"=> Error reading data, check the Trace file!\n");
			}
		if(r == OK) {
			if(LengthOf(pp_a) > ZERO) {
				BPPrintMessage(1,odInfo,"\n🔎 Analyzing new selection...\n");
				if(TraceProduce && !TraceDetail) {
					r = PrintArg(FALSE,FALSE,TRUE,FALSE,FALSE,FALSE,stdout,wData,pp_Scrap,pp_a);
					BPPrintMessage(1,odInfo,"\n");
					}
				r = AnalyzeBuffer(pp_a,learn,templates,all,pos,&result,remark);
				}
			else BPPrintMessage(1,odInfo,"\n🔎 Comment:\n%s",Message);
			// 'Message' has been filled in ReadToBuff()
			}
		MyDisposeHandle((Handle*)pp_a);
		if(r == ABORT || r == EXIT) goto END;
		else r = OK;
		if(neworigin >= end) goto END;
		origin = neworigin;
		}
END:
	MyDisposeHandle((Handle*)&p_line);
	return(r);
	}


int SetWeights(void) {
	// OBSOLETE
	int r,w,igram,irul;

	if(CompileCheck() != OK) return(MISSED);
	if(Gram.p_subgram == NULL || Gram.number_gram < 1) return(MISSED);

TRY:
	if((r=AnswerWith("Set weights to...","0",Message)) == ABORT) return(OK);
	w = (int) atol(Message); 	// Don't use atoi() because int's are 4 bytes
	if(w < 0) {
		BPPrintMessage(0,odError,"=> Weights should not be negative"); goto TRY;
		}
	for(igram=1; igram <= Gram.number_gram; igram++) {
		for(irul=1; irul <= (*(Gram.p_subgram))[igram].number_rule; irul++) {
			(*((*(Gram.p_subgram))[igram].p_rule))[irul].weight = w;
			}
		}
	return(AdjustWeights());
	}

int AdjustWeights(void) {	// Copy weights in memory to grammar window
	// OBSOLETE
	int i,j,igram,irul,newsubgram,dif,gap;
	long pos,posline,posmax,pos1,pos2;
	char **p_line,*p,*q,c;

	if(IsEmpty(wGrammar)) return(0);
	pos = posline = ZERO; igram = irul = 1;
	posmax = GetTextLength(wGrammar);
	ShowMessage(TRUE,wMessage,"Copying weights to all rules...");
	p_line = NULL;
	while(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) == OK) {
		PleaseWait();
		if((*p_line)[0] == '\0') goto NEXTLINE;
		j = MyHandleLen(p_line); while(j > 0 && MySpace((*p_line)[j])) j--;
		if(j == 0) goto NEXT;
		for(i=0; i < WMAX; i++) {
			if(FilePrefix[i][0] == '\0') continue;
			q = &(FilePrefix[i][0]);
			if(Match(TRUE,p_line,&q,4)) goto NEXT;
			}
		if(Mystrcmp(p_line,"DATA:") == 0) goto END;
		if(Mystrcmp(p_line,"COMMENT:") == 0) goto END;
		if(Mystrcmp(p_line,"TIMEPATTERNS:") == 0) {
			do {
				if(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) != OK) goto END;
				if((*p_line)[0] == '\0') continue;
				}
			while((*p_line)[0] != '-' || (*p_line)[1] != '-');
			goto NEXT;
			}
		if(Mystrcmp(p_line,"TEMPLATES:") == 0) {
			do {
				if(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) != OK) goto END;
				if((*p_line)[0] == '\0') continue;
				}
			while((*p_line)[0] != '-' || (*p_line)[1] != '-');
			goto NEXT;
			}
		newsubgram = FALSE;
		if((*p_line)[0] == '-' && (*p_line)[MyHandleLen(p_line)-1] == '-') {
			newsubgram = TRUE;
			for(i=0; i < MAXARROW; i++) {
				if(strstr(*p_line,Arrow[i]) != NULLSTR) newsubgram = FALSE;
				}
			}
		if(newsubgram) {
			igram++; irul = 1;
			goto NEXT;
			}
		i = 0;
		p = &(*p_line)[i]; if(irul < 2 && GetSubgramType(&p) > -1) goto NEXT;
		p = &(*p_line)[i]; if(irul < 2 && SkipGramProc(&p) == OK) goto NEXT;
		p = &(*p_line)[i]; q = &GRAMstring[0];
		if(Match(FALSE,p_line,&q,5)) {
			i += 5; while(i < j && (!MySpace(c=(*p_line)[i]))) i++; 
			}
		while(MySpace(c=(*p_line)[i]) && i < j) i++;
		if((*p_line)[i] == '[') {
			while((*p_line)[++i] != ']' && i < j){};
			i++;
			}
		if(i >= j) goto NEXT;
		for(i=i; i < j; i++) {
			while(MySpace(c=(*p_line)[i]) && i < j) i++;
			if((*p_line)[i] == '[')
				while((*p_line)[++i] != ']' && i < j){};
			if((*p_line)[i] == '<') {
	//		if((*p_line)[i] == '<' || (*p_line)[i] == '\334') {
				pos1 = posline + gap + i + 1; pos2 = pos1;
				while((*p_line)[++i] != '>' && i < j) pos2++;
	//			while((*p_line)[++i] != '>' && (*p_line)[i] != '\334' && i < j) pos2++;
				SetSelect(pos1,pos2,TEH[wGrammar]);
				TextDelete(wGrammar);
				my_sprintf(Message,"%ld",
					(long)((*((*(Gram.p_subgram))[igram].p_rule))[irul].weight));
				Print(wGrammar,Message);
				dif = strlen(Message) - (pos2 - pos1);
				pos += dif; posmax += dif;
				break;
				}
			else {	// No weight found.  Create one.
				pos1 = posline + gap + i;
				SetSelect(pos1,pos1,TEH[wGrammar]);
				my_sprintf(Message," <%ld> ",
					(long)((*((*(Gram.p_subgram))[igram].p_rule))[irul].weight));
				Print(wGrammar,Message);
				dif = strlen(Message);
				pos += dif; posmax += dif;
				break;
				}
			}
		irul++;
NEXT:
		posline = pos;
	NEXTLINE: ;
		}
END:
	MyDisposeHandle((Handle*)&p_line);
	return(OK);
	}


int ProduceAll(t_gram *p_gram,tokenbyte ***pp_a,int template) {
	int i,igram,irul,irep,r,showmessages,depth,weightloss,endgram,mode;
	long maxdepth,length,****p_flag,****p_weight;
	tokenbyte ****p_stack;
	OSErr io;
	UInt64 time_end_compute;

// DisplayGrammar(&Gram,wData,TRUE,TRUE,FALSE);
	if(template && ShowNotBP(p_gram) != OK) return(OK);

	p_flag = NULL; p_weight = NULL;
	depth = 0;
	maxdepth = 20L;
	ProduceStackIndex = DisplayStackIndex = SkipFlag = FALSE;
	if(MaxConsoleTime > 0L)
			time_end_compute = getClockTime() + ((UInt64) MaxConsoleTime * 1000000);
	else time_end_compute = 0L;
	HideMessages = TRUE;

	if(Varweight) {
		if(ResetRuleWeights(&Gram,0) == ABORT) { // rule.w = rule.weight
			if(CompileCheck() != OK) return(OK);
			}
		weightloss = TRUE;
		}
	if(!template) my_sprintf(Message,"👉 Producing all possible items...\n");
	else {
		my_sprintf(Message,"👉 Producing templates...\n");
		TraceProduce = FALSE;
		}
	BPPrintMessage(1,odInfo,Message);
	(**(pp_a))[0] = T0; (**(pp_a))[1] = 10; // 'S'
	(**(pp_a))[2] = TEND; (**(pp_a))[3] = TEND;
	if((p_stack = (tokenbyte****) GiveSpace((Size) maxdepth * sizeof(tokenbyte**))) == NULL) return(ABORT);
	if(Jflag > 0) {
		BPPrintMessage(1,odInfo,"Jflag = %d\n",Jflag);
		for(i=1; i <= Jflag; i++) (*p_Flag)[i] = ZERO;
		if((p_flag = (long****) GiveSpace((Size) maxdepth * sizeof(long**))) == NULL) {
			r = ABORT; goto END;
			}
		}
	ResetRuleWeights(&Gram,0); // rule.w = rule.weight
	if((p_weight=(long****) GiveSpace((Size) maxdepth * sizeof(long**))) == NULL) {
		r = ABORT; goto END;
		}
	if(!template) {
		DataOrigin = GetTextLength(OutputWindow);
		SetSelect(DataOrigin,DataOrigin,TEH[OutputWindow]);
		}
	Prod = 1.; r = OK;
	length = LengthOf(pp_a);
	if(template) {
		mode = TEMP;
		endgram = LastStructuralSubgrammar();
		if(endgram == ABORT) goto END;
		if(endgram == 0) {
			BPPrintMessage(0,odError,"=> This grammar has no structural rules\nand does not require templates\n");
			goto END;
			}
		BPPrintMessage(1,odInfo,"Last structural grammar = %d\n",endgram);
		Print(wData,"----------\nTEMPLATES:\n");
		// if((r=DeleteTemplates()) != OK) goto END;
		}
	else {
		mode = PROD;
		endgram = p_gram->number_gram;
/*		if((r = Answer("Try all rules\nin all grammars",'Y')) == ABORT) goto END;
		if(r == OK) endgram = p_gram->number_gram;
		else {
			r = OK;
			if((endgram=LastGrammarWanted(p_gram->number_gram)) == ABORT) goto END;
			} */
		}
	igram = irul = irep = 1;
	showmessages = ShowMessages;
	if(!template) ShowMessages = FALSE;
	if((r = ShowItem(FALSE,pp_a,FALSE,mode,TRUE)) == ABORT || r == FINISH || r == EXIT) goto END;
	r = AllFollowingItems(p_gram,pp_a,p_weight,p_flag,&length,igram,irul,irep,TRUE,
		template,endgram,p_stack,&depth,&maxdepth,mode,time_end_compute);
	ShowMessages = showmessages;
	if(!template) BPPrintMessage(1,odInfo,"👉 %d items have been produced\n",ItemNumber);
	else  BPPrintMessage(1,odInfo,"👉 %d templates have been produced\n",TemplateNumber);
	if(template) Print(wData,"---------\n");
END:
	MyDisposeHandle((Handle*)&p_stack);
	MyDisposeHandle((Handle*)&p_weight);
	MyDisposeHandle((Handle*)&p_flag);
	HideMessages = FALSE;
	return(r);
	}


int AllFollowingItems(t_gram *p_gram,tokenbyte ***pp_a,long ****p_weight,long ****p_flag,
	long *p_length,int igram,int irul,int irep,int all,int template,int endgram,tokenbyte ****p_stack,
	int *p_depth,long *p_maxdepth,int mode,UInt64 time_end_compute) {
	int icandidate,r,w,repeat,changed,grtype,nrep,old_gram,old_rul,new_gram,new_rul,force;
	static int try_number = 1;
	long leftpos,lastpos,incmark,new_pos;
	long ipos = ZERO;
	icandidate = nrep = old_gram = old_rul = 0;

	if(!Improvize && !Interactive && time_end_compute > 0L && getClockTime() > time_end_compute) {
		EmergencyExit = TRUE;
		BPPrintMessage(1,odError,"=> (6) Maximum allowed time (%d seconds) has been spent in AllFollowingItems(). Stopped computing...\n➡ This limit can be modified in the settings\n\n",MaxConsoleTime);
		return ABORT;
		}
	if(FALSE && igram > p_gram->number_gram) {
		BPPrintMessage(1,odError,"=> Err. AllFollowingItems(). igram (%d) > number_gram (%d) [1]\n",igram,p_gram->number_gram);
		return ABORT;
		}
	if(FALSE && irul > (*(p_gram->p_subgram))[igram].number_rule) {
		BPPrintMessage(1,odError,"=> Err. AllFollowingItems(). irul (%d) > number_rule (%d) [1]\n",irul,(*(p_gram->p_subgram))[igram].number_rule);
		return ABORT;
		}
	if((grtype=(*(p_gram->p_subgram))[igram].type) == SUBtype || grtype == SUB1type || grtype == POSLONGtype) {
		BPPrintMessage(1,odError,"=> Can't produce all items in 'SUB' or 'SUB1' or 'POSLONG' subgrammar gram#%d\n",igram);
		return ABORT;
		}
	irep = 1;
NEXTPOS:
	(*p_length) = LengthOf(pp_a);
	old_gram = igram; old_rul = irul;
	if(trace_produce_all) BPPrintMessage(1,odInfo,"\n%d) NextDerivation igram = %d irul = %d icandidate = %d ipos = %d, irep = %d\n",try_number,igram,irul,icandidate,ipos,irep);
	if((r = NextDerivation(pp_a,p_length,&igram,&irul,&ipos,&icandidate,mode,time_end_compute)) == OK) {
		if(trace_produce_all) BPPrintMessage(1,odInfo,"PUSH %d\n",(*p_depth));
		if(igram > endgram) {
			if(template) {
				if(trace_produce_all) BPPrintMessage(1,odInfo,"Producing terminals: igram = %d, endgram = %d\n",igram,endgram);
	//			if(PushStack(pp_a,&p_weight,&p_flag,p_length,&p_stack,p_depth,p_maxdepth) != OK) return ABORT;
				DeriveMore(pp_a,p_length,&igram,&irul,&ipos,&icandidate,mode,time_end_compute);
	//			if(PullStack(pp_a,p_weight,p_flag,p_length,p_stack,p_depth,p_maxdepth) != OK) return(ABORT);
				}
			force = FALSE;
			goto END;
			}
		if(PushStack(pp_a,&p_weight,&p_flag,p_length,&p_stack,p_depth,p_maxdepth) != OK) return ABORT;
		grtype = ORDtype;
		repeat = TRUE;	// This forces imode to 1 in Insert()
		leftpos = ZERO; // Not used
		if(trace_produce_all) BPPrintMessage(1,odInfo,"Derive igram = %d irul = %d ipos = %d\n",igram,irul,ipos);
		r = Derive(pp_a,p_gram,pp_a,p_length,igram,irul,ipos,&leftpos,grtype,repeat,&changed,&lastpos,&incmark,mode,time_end_compute);
		if(r < ZERO) {
			BPPrintMessage(1,odError,"=> Could not derive in igram = %d irul = %d\n",igram,irul);
			return r; // Happens if buffer problem
			}
		if((r = ShowItem(FALSE,pp_a,FALSE,mode,TRUE)) != OK) return r;
		// Check '_repeat', '_goto'
		nrep = (*((*(p_gram->p_subgram))[igram].p_rule))[irul].repeat;
		if(nrep == 0) irep = 0;
		new_gram = (*((*(p_gram->p_subgram))[igram].p_rule))[irul].gotogram;
		new_rul = (*((*(p_gram->p_subgram))[igram].p_rule))[irul].gotorule;
		if(nrep > 0) {
			if(irep <= nrep) {
				if(trace_produce_all) BPPrintMessage(1,odInfo,"repeat irep = %d nrep = %d\n",irep,nrep);
				irep++;
				ipos += 2L;
				goto NEXTPOS;
				}
			BPPrintMessage(1,odInfo,"=> Gram#%d[%d] _repeat(%d): this rule is repeating and could create an infinite size. It has been used only %d times.\n",igram,irul,nrep,nrep);
			(*((*(p_gram->p_subgram))[igram].p_rule))[irul].w = 0;
			// Rule will no longer be candidate. Even PullStack() will not restore its weight.
			}
		if(new_gram > 0) {
			if(trace_produce_all) BPPrintMessage(1,odInfo,"_goto: new_gram = %d new_rul = %d\n",new_gram,new_rul);
			r = AllFollowingItems(p_gram,pp_a,p_weight,p_flag,p_length,new_gram,new_rul,irep,all,template,endgram,p_stack,p_depth,p_maxdepth,mode,time_end_compute);
			if(r == ABORT || r == EXIT) return r;
			if(PullStack(pp_a,p_weight,p_flag,p_length,p_stack,p_depth,p_maxdepth) != OK) {
				BPPrintMessage(0,odError,"=> PullStack() != OK in AllFollowingItems()\n");
				return(ABORT);
				}
			if(trace_produce_all) BPPrintMessage(1,odInfo,"PULL %d\n",(*p_depth));
			ipos += 2L;
			goto NEXTPOS;
			}
		if(ChangeFlagsInRule(p_gram,igram,irul) != OK) {
			BPPrintMessage(1,odError,"=> Could not change flags in igram = %d irul = %d\n",igram,irul);
			return ABORT;
			}
		if(Varweight) {
			w = (*((*(p_gram->p_subgram))[igram].p_rule))[irul].w;
			w += (*((*(p_gram->p_subgram))[igram].p_rule))[irul].incweight;
			if(w < 0) w = 0;
			(*((*(p_gram->p_subgram))[igram].p_rule))[irul].w = w;
			}
		try_number++;
		r = AllFollowingItems(p_gram,pp_a,p_weight,p_flag,p_length,igram,irul,irep,all,template,endgram,p_stack,p_depth,p_maxdepth,mode,time_end_compute);
		if(PullStack(pp_a,p_weight,p_flag,p_length,p_stack,p_depth,p_maxdepth) != OK) {
			BPPrintMessage(0,odError,"=> PullStack() != OK in AllFollowingItems()\n");
			return(ABORT);
			}
		if(trace_produce_all) BPPrintMessage(1,odInfo,"PULL %d\n",(*p_depth));
		if(r == ABORT || r == EXIT) return r;
		ipos += 2L;
		goto NEXTPOS;
		}
	force = FALSE;
END:
	if(CheckItemProduced(p_gram,old_gram,pp_a,p_length,template,mode,force) == ABORT) return(ABORT);
	// Look for '_failed'				
	if(old_gram > 0 && (igram = (*((*(p_gram->p_subgram))[old_gram].p_rule))[old_rul].failedgram) > 0) {
		irul = (*((*(p_gram->p_subgram))[old_gram].p_rule))[old_rul].failedrule;
		if(trace_produce_all) BPPrintMessage(1,odInfo,"_failed, goto: igram = %d irul = %d\n",igram,irul);
		ipos += 2L;
		goto NEXTPOS;
		}
	check_and_remove_duplicate_last_line(OutFileName,!template);
	return(r);
	}


int PushStack(tokenbyte ***pp_a,long *****pp_weight,long *****pp_flag,long *p_length,
	tokenbyte *****pp_stack,int *p_depth,long *p_maxdepth) {
	long i,**ptr4;
	int igram,irul;
	Handle ptr;
	tokenbyte **ptr2;
	long **ptr3;
	if((++(*p_depth)) >= (*p_maxdepth)) {
		if(ThreeOverTwo(p_maxdepth) != OK) return(ABORT);
		BPPrintMessage(1,odInfo,"Increasing stack depth to %ld levels\n",(*p_maxdepth));
		ptr = (Handle) (*pp_stack);
		if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
		(*pp_stack) = (tokenbyte****) ptr;
		ptr = (Handle) (*pp_weight);
		if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
		(*pp_weight) = (long****) ptr;
		if((*pp_flag) != NULL) {
			ptr = (Handle) (*pp_flag);
			if((ptr = IncreaseSpace(ptr)) == NULL) return(ABORT);
			(*pp_flag) = (long****) ptr;
			}
		}
	if((ptr2 = (tokenbyte**) GiveSpace((Size)(*p_length+2L) * sizeof(tokenbyte))) == NULL)
		return(ABORT);
	(**pp_stack)[(*p_depth)] = ptr2;
	for(i=ZERO; i < (*p_length+2L); i++) (*((**pp_stack)[(*p_depth)]))[i] = (**pp_a)[i];
	if((*pp_flag) != NULL) {
		if((ptr4 = (long**) GiveSpace((Size)(Jflag+1) * sizeof(long))) == NULL) return(ABORT);
		(**pp_flag)[(*p_depth)] = ptr4;
		for(i = 1L; i <= Jflag; i++) (*((**pp_flag)[(*p_depth)]))[i] = (*p_Flag)[i];
		}
	if((ptr3 = (long**) GiveSpace((Size)(MaxRul+1) * (Gram.number_gram + 1) * sizeof(long)))
		== NULL) return(ABORT);
	(**pp_weight)[(*p_depth)] = ptr3;
	for(igram = 1,i = 0; igram <= Gram.number_gram; igram++) {
		for(irul=1; irul <= (*(Gram.p_subgram))[igram].number_rule; irul++) {
		//	printf("igram = %d irul = %d w = %d i = %ld depth = %d\n",igram,irul,(*((*(Gram.p_subgram))[igram].p_rule))[irul].w,i,*p_depth);
			(*((**pp_weight)[(*p_depth)]))[i] = (*((*(Gram.p_subgram))[igram].p_rule))[irul].w;
			i++;
			}
		}
	return(OK);
	}

int PullStack(tokenbyte ***pp_a,long ****p_weight,long ****p_flag,long *p_length,
	tokenbyte ****p_stack,int *p_depth,long *p_maxdepth) {
	int p,q;
	long i,igram,irul;
	Handle ptr;

	if((*p_depth) < 0  || (*p_depth) >= *p_maxdepth) {
		BPPrintMessage(1,odError,"=> Err. PullStack(). *p_depth < 0  || (*p_depth) >= *p_maxdepth\n");
		return(ABORT);
		}
	(*p_length) = ZERO;
	for(i=0; ; i+=2) {
		p = (*((*p_stack)[(*p_depth)]))[i];
		q = (*((*p_stack)[(*p_depth)]))[i+1];
		if(p == TEND && q == TEND) break;
		(**pp_a)[i] = p; (**pp_a)[i+1] = q;
		(*p_length) += 2;
		}
	(**pp_a)[i] = (**pp_a)[i+1] = TEND;
	ptr = (Handle) (*p_stack)[(*p_depth)];
	MyDisposeHandle(&ptr);
	(*p_stack)[(*p_depth)] = NULL;
	if(p_flag != NULL && (*p_flag)[(*p_depth)] != NULL) {
		for(i=1; i <= Jflag; i++) (*p_Flag)[i] = (*((*p_flag)[(*p_depth)]))[i];
		ptr = (Handle) (*p_flag)[(*p_depth)];
		MyDisposeHandle(&ptr);
		(*p_flag)[(*p_depth)] = NULL;
		}
	for(igram=1,i=0; igram <= Gram.number_gram; igram++) {
		for(irul=1; irul <= (*(Gram.p_subgram))[igram].number_rule; irul++) {
			if(!(AllItems && (*((*(Gram.p_subgram))[igram].p_rule))[irul].repeat > 0 && (*((*(Gram.p_subgram))[igram].p_rule))[irul].w == 0))
				// This happens in a repeating rule when max number of repetitions has been reached
				(*((*(Gram.p_subgram))[igram].p_rule))[irul].w = (*((*p_weight)[(*p_depth)]))[i];
			i++;
			}
		}
	ptr = (Handle) (*p_weight)[(*p_depth)];
	MyDisposeHandle(&ptr);
	(*p_weight)[(*p_depth)] = NULL;
	(*p_depth)--;
	return(OK);
	}


int LastGrammarWanted(int igram) {
	char defaultvalue[MAXFIELDCONTENT],value[MAXFIELDCONTENT];
	int r,endgram,wantgram;

	endgram = Gram.number_gram;
	if(endgram == 1 || igram == 1) return(igram);
	my_sprintf(defaultvalue,"%ld",(long)igram);
	wantgram = igram;

	TRY:
	if(!ScriptExecOn && !AEventOn) {
		if((r=AnswerWith("Last grammar in which all rules should be tried?",
				defaultvalue,value)) != OK) return(r);
		wantgram = (int) atol(value); 	// Don't use atoi() because int's are 4 bytes
		if(wantgram < 1 || wantgram > endgram) {
			my_sprintf(Message,"Range should be [1,%ld]. Try again...",(long)endgram);
			BPPrintMessage(0,odError,"%s",Message);
			goto TRY;
			}
		}
	return(wantgram);
	}

int DeriveMore(tokenbyte ***pp_a,long *p_length,int *p_igram,int *p_irul,
	long *p_ipos,int *p_icandidate,int mode,UInt64 time_end_compute) {
	int r,repeat,changed,grtype;
	long leftpos,lastpos,incmark;
	repeat = TRUE;
	grtype = ORDtype;
	do	{
		r = Derive(pp_a,&Gram,pp_a,p_length,*p_igram,*p_irul,*p_ipos,&leftpos,grtype,repeat,&changed,&lastpos,&incmark,mode,time_end_compute);
		r = NextDerivation(pp_a,p_length,p_igram,p_irul,p_ipos,p_icandidate,mode,time_end_compute);
		}
	while(r == OK);
	// BPPrintMessage(1,odInfo,"@@ Last igram = %d\n",(*p_igram - 1));
	CheckItemProduced(&Gram,0,pp_a,p_length,TRUE,mode,TRUE);
	return(r);
	}

int NextDerivation(tokenbyte ***pp_a,long *p_length,int *p_igram,int *p_irul,
	long *p_ipos,int *p_icandidate,int mode,UInt64 time_end_compute) {
	int r,nb_candidates,**p_prefrule,**p_candidate,maxpref,freedom,equalweight,maxrul,
		repeat;
	tokenbyte instan[MAXLIN],meta[MAXMETA2],meta1[MAXMETA2];
	long **p_pos,leftpos,istart,jstart,pos,length,lenc1,**p_totwght;

	maxrul = (*(Gram.p_subgram))[*p_igram].number_rule + 1;
	if((p_totwght = (long**) GiveSpace((Size)maxrul * sizeof(long))) == NULL)
		return(ABORT);
	if((p_pos = (long**) GiveSpace((Size)maxrul * sizeof(long))) == NULL)
		return(ABORT);
	if((p_candidate = (int**) GiveSpace((Size)maxrul * sizeof(int))) == NULL)
		return(ABORT);
	if((p_prefrule = (int**) GiveSpace((Size)maxrul * sizeof(int))) == NULL)
		return(ABORT);
	leftpos = maxpref = 0;
	repeat = FALSE;
//	printf("type = %d *p_igram = %d\n",(*(Gram.p_subgram))[*p_igram].type,*p_igram);
	nb_candidates = FindCandidateRules(pp_a,&Gram,1,*p_igram,(*(Gram.p_subgram))[*p_igram].type,p_candidate,p_totwght,p_pos,p_prefrule,leftpos,&maxpref,&freedom,repeat,mode,&equalweight,FALSE,time_end_compute);
	if(trace_produce_all) BPPrintMessage(1,odInfo,"igram = %d, nb_candidates = %d, icandidate = %d\n",(*p_igram),nb_candidates,(*p_icandidate));
	if(nb_candidates <= (*p_icandidate)) {
		if(nb_candidates == ABORT || nb_candidates == EXIT) {
			r = nb_candidates; goto QUIT;
			}
NEXTGRAM:
		if(++(*p_igram) > Gram.number_gram) {
			r = MISSED; goto QUIT;
			}
		(*p_icandidate) = 0; (*p_ipos) = 0;
		MyDisposeHandle((Handle*)&p_candidate);
		MyDisposeHandle((Handle*)&p_totwght);
		MyDisposeHandle((Handle*)&p_pos);
		MyDisposeHandle((Handle*)&p_prefrule);
		return(NextDerivation(pp_a,p_length,p_igram,p_irul,p_ipos,p_icandidate,mode,time_end_compute));
		}
FOUND:
	if((*p_irul) != (*p_candidate)[*p_icandidate]) (*p_ipos) = 0;
	if((*p_ipos) < (*p_pos)[*p_icandidate]) (*p_ipos) = (*p_pos)[*p_icandidate];
	(*p_irul) = (*p_candidate)[*p_icandidate];
	if((*(Gram.p_subgram))[*p_igram].type == LINtype) {
		if((*p_ipos) == (*p_pos)[*p_icandidate]) {
			r = OK;
			goto QUIT;
			}
		else goto NEXTCANDIDATE;
		}
	for(pos = (*p_ipos); pos < (*p_length); pos += 2L) {
		r = Found(*p_irul,pp_a,ORDtype,(*((*(Gram.p_subgram))[*p_igram].p_rule))[*p_irul].p_leftarg,0,
				(*((*(Gram.p_subgram))[*p_igram].p_rule))[*p_irul].leftnegcontext,&lenc1,pos,TRUE,
				instan,meta,meta1,&istart,&jstart,&length,
				(*((*(Gram.p_subgram))[*p_igram].p_rule))[*p_irul].ismeta,time_end_compute);
		if(r == ABORT) goto QUIT; // Fixed by BB 7 Nov 2020
		if(r && OkContext(pp_a,ORDtype,(*((*(Gram.p_subgram))[*p_igram].p_rule))[*p_irul],pos,length,meta,instan,mode,time_end_compute)) {
			(*p_ipos) = pos;
			r = OK;
			goto QUIT;
			}
		}
NEXTCANDIDATE:
	if(++(*p_icandidate) >= nb_candidates) goto NEXTGRAM;
	(*p_ipos) = 0;
	goto FOUND;
QUIT:
	MyDisposeHandle((Handle*)&p_candidate);
	MyDisposeHandle((Handle*)&p_totwght);
	MyDisposeHandle((Handle*)&p_pos);
	MyDisposeHandle((Handle*)&p_prefrule);
	return(r);
	}


int LastStructuralSubgrammar(void) {
	int igram,irul,found,ilast;
	ilast = 0;
	for(igram=1; igram <= Gram.number_gram; igram++) {
		found = FALSE;
		for(irul=1; irul <= (*(Gram.p_subgram))[igram].number_rule; irul++) {
			if(StructuralRule(igram,irul)) {
	/*			my_sprintf(Message,"igram=%ld  irul=%ld  is structural\n",(long)igram,
					(long)irul);
				Println(wTrace,Message); */
				found = TRUE; break;
				}
			}
		if(found) ilast = igram;
		}
	if(ilast == 0) return(ilast);
//	return(LastGrammarWanted(ilast));
	return(ilast);
	}


int StructuralRule(int igram, int irul) {
	t_rule rule;
	tokenbyte **p_arg;
	int i,i0,i1,p,q,lenc,funct;

	// Rule is structural if some structure markers are found in its argument, yet not in its left or right context.
	rule = (*((*(Gram.p_subgram))[igram].p_rule))[irul];
	funct = rule.operator;
	if(funct == 2) return(FALSE);	// "<--"
	p_arg = rule.p_rightarg;
	if(p_arg == NULL) return(FALSE);
	// We will ignore the left and right contexts
	lenc = 4 * (*((*(Gram.p_subgram))[igram].p_rule))[irul].leftnegcontext;
	i0 = (*((*(Gram.p_subgram))[igram].p_rule))[irul].leftoffset + lenc;
	i1 = (int) LengthOf(&p_arg) - 1 -(*((*(Gram.p_subgram))[igram].p_rule))[irul].rightoffset;
	if(i1 < 0) return FALSE; // An error was found
//	BPPrintMessage(1,odInfo,"@@ gram#%d [%d]\n",igram,irul);
	for(i=i0; ((*p_arg)[i] != TEND || (*p_arg)[i+1] != TEND) && i < i1; i+=2) {
		p = (int) (*p_arg)[i]; q = (int) (*p_arg)[i+1];
		switch(p) {
			case T2:		// Parenthesis
			case T5:		// Homomorphism
	/*			my_sprintf(Message,"Found %ld.%ld position %ld i0=%ld  i1=%ld",
					(long)p,(long)q,(long)i,(long)i0,(long)i1);
				Println(wTrace,Message);
				my_sprintf(Message,"lenc=%ld  LengthOf(&p_arg)=%ld  (*((*(Gram.p_subgram))[igram].p_rule))[irul].leftoffset=%ld  (*((*(Gram.p_subgram))[igram].p_rule))[irul].rightoffset=%ld",
					(long)lenc,(long)LengthOf(&p_arg),(long)(*((*(Gram.p_subgram))[igram].p_rule))[irul].leftoffset,
					(long)(*((*(Gram.p_subgram))[igram].p_rule))[irul].rightoffset);
				Println(wTrace,Message);
				for(i=0; ((*p_arg)[i] != TEND || (*p_arg)[i+1] != TEND); i+=2) {
					my_sprintf(Message,"%ld.%ld ",(long)(*p_arg)[i],(long)(*p_arg)[i+1]);
					Print(wTrace,Message);
					}
				Print(wTrace,"\n");  */
				return(TRUE);
			case T0:
				switch(q) {
					case 3:		// '+'
					case 4:		// ':'
					case 5:		// ';'
					case 6:		// '='
			//		case 11:	// '/' never found because illicit
					case 25:	// '\'
						return(TRUE);
					}
			}
		}
	return(FALSE);
	}


int NoVariable(tokenbyte ***pp_a) {
	int i,p,q;
	for(i=0;((p=(**pp_a)[i]) != TEND || (**pp_a)[i+1] != TEND); i+=2) {
		q = (**pp_a)[i+1];
		if(p == T0 && q == 10) return(FALSE);	// 'S'
		if(p == T4 && ((Gram.p_subgram != NULL && p_VarStatus != NULL
			&& q <= Jvar && (((*p_VarStatus)[q] & 1) || ((*p_VarStatus)[q] & 4)))
				|| ((*p_VarStatus)[q] == 0 && (!CompiledGr))))
					return(FALSE);
		}
	return(TRUE);
	}


int MakeTemplate(tokenbyte ***pp_a) {
	unsigned long i;
	tokenbyte m,p,q;

	ClearMarkers(pp_a,TRUE);
	for(i=ZERO; ((m=(**pp_a)[i]) != TEND || (**pp_a)[i+1] != TEND); i+=2L) {
		p = (**pp_a)[i+1];
		if(m == T3 || m == T7 || m == T25) {
			// Terminal or out-time object or simple note
			if(p >= 0) {
				(**pp_a)[i] = T3; (**pp_a)[i+1] = 0;	// '_'
				}
			}
		if(m == T1) {
			// Integer silence, or numerator/denominator of a fractional silence: kept in the template 2026-11-10
			// ClearMarkers() has removed the speed markers '/n' and the initial setting section
			if(i >= 2L && (**pp_a)[i-2] == T0 && ((q=(**pp_a)[i-1]) == 21 || q == 24 || q == 25)) {
				BPPrintMessage(0,odError,"=> Can't write template with scaling or speed marker '*', '**' or '\\' followed by a number\n");
				return(NO);
				}
			i += 2L; // A number takes two T1 tokens
			continue;
			}
		if(m == T4) return(NO); // Variable
		if(m == T0 && p == 10) return(NO); // 'S'
		}
	// ClearMarkers(pp_a,FALSE);
	return(OK);
	}


int ClearMarkers(tokenbyte ***pp_a,int isgrammar) {
// Suppress tempo markers
	unsigned long i,j,k;
	tokenbyte m,p,q;
	int setting_sections;

	if(pp_a == NULL || (*pp_a) == NULL || (**pp_a) == NULL) {
		BPPrintMessage(0,odError,"=> Err. ClearMarkers(). pp_a == NULL || (*pp_a) == NULL || (**pp_a) == NULL");
		return(OK);
		}
	// BPPrintMessage(1,odInfo,"@@ Clearing markers\n");
	setting_sections = FALSE;
	m = (**pp_a)[ZERO]; p = (**pp_a)[1L];
	if(m == T0 && p == 21) setting_sections = TRUE;
	if(m == T1) {
		// Initial numbers are a setting section, e.g. "4+4/6", if followed by '+' or '/', as in PolyMake(). Otherwise they are silences. 2026-11-10
		for(j=ZERO; (m=(**pp_a)[j]) == T1 || (m == T0 && (**pp_a)[j+1] == 3); j+=2L)
			if(m == T0) setting_sections = TRUE; // '+'
		if(m == T0 && (**pp_a)[j+1] == 11) setting_sections = TRUE; // '/'
		}
	for(i=k=ZERO; ;) {
		m = (**pp_a)[i+k]; p = (**pp_a)[i+k+1L];
		// BPPrintMessage(1,odInfo,"@@ m = %d, p = %d\n",m,p);
		if(setting_sections && m == T0 && p == 21)	{ // '*'
			k += 6; continue;
			}
		if(setting_sections && m == T1)	{ // number
			k += 4; continue;
			}
		if(setting_sections && m == T0 && p == 3)	{ // '+'
			k += 2; continue;
			}
		if(m == T43 && i == ZERO) { // _tempo() before anything else, like a setting section. Otherwise it is kept, it belongs to templates 2026-11-10
			k += 2; continue;
			}
		if(m == T0 && p == 11)	{ // '/'
			if(!setting_sections && i >= 4L && (**pp_a)[i-4] == T1 && (**pp_a)[i-2] == T1
					&& (i < 6L || (**pp_a)[i-6] != T0 || ((q=(**pp_a)[i-5]) != 21 && q != 24 && q != 25 && q != 11))) {
				// Fractional silence, e.g. "3/2": keep it 2026-11-10
				}
			else {
				k += 6; continue;
				}
			}
		switch(m) {
			case T11: // _vel()
			case T12: // _velcont, _panstep, etc.
			case T13: // _script()
			case T14: // _mod()
			case T15: // _pitchbend()
			case T16: // _press()
			case T17: // _switchon()
			case T18: // _switchoff()
			case T19: // _volume()
			case T20: // _legato()
			case T21: // _pitchrange()
			case T22: // _pitchrate()
			case T23: // _modrate()
			case T24: // _pressrate()
			case T26: // _transpose()
			case T27: // _volumerate()
			case T28: // _volumecontrol()
			case T29: // _pan()
			case T30: // _panrate()
			case T31: // _pancontrol()
			case T32: // _ins()
			case T33: // _step()
			case T34: // _cont()
			case T35: // _value()
			case T36: // _fixed()
			case T38: // _rndvel()
			case T41: // _rndtime()
			case T42: // _srand()
		//	case T43: // _tempo(), see above
			case T44: // _scale()
			case T45: // _capture()
			case T46: // _part()
				k += 2; continue;
			break;
			}
		if(m == T0 && p == 7) {		// beat marker '•'
			// BPPrintMessage(1,odInfo,"=> Clearing marker\n");
			if(!isgrammar) {
				if(!Grammar_has_periods) {
					k += 2; continue;
					}
				}
			else Grammar_has_periods = TRUE;
			}
		if(k > 0) {
			(**pp_a)[i] = m;
			(**pp_a)[i+1] = p;
			}
		if(m != T1 && (m != T0 || p != 3) && (m != T0 || p != 11)) setting_sections = FALSE;
		i += 2L;
		if(m == TEND && p == TEND) break;
		}
	return(ExpandIntegerSilences(pp_a));
	}


int ExpandIntegerSilences(tokenbyte ***pp_a) {
// Replace integer silence 'n' with '-' followed by n-1 '_', as PolyMake() does, so that rules, items and templates are compared in the same form during analysis 2026-11-10
// Not changed: fractional silences, e.g. "3/2", numbers following '*', '**', '' or '/', and ratios followed by ',' in polymetric expressions, e.g. "{2, A B}"
	unsigned long i,j,length,newlength;
	long n;
	tokenbyte m,q,**p_b;
	int found;

	if(pp_a == NULL || (*pp_a) == NULL || (**pp_a) == NULL) return(OK);
	length = newlength = ZERO; found = FALSE;
	for(i=ZERO; ; i+=2L) {
		m = (**pp_a)[i];
		if(m == TEND && (**pp_a)[i+1] == TEND) break;
		if(m == T1 && (**pp_a)[i+2] == T1) {
			if((n = IntegerSilence(*pp_a,i)) > 0) {
				newlength += 2L * n; found = TRUE;
				}
			else newlength += 4L;
			i += 2L; continue;
			}
		newlength += 2L;
		}
	if(!found) return(OK);
	length = i + 2L;
	newlength += 2L;
	if((p_b = (tokenbyte**) GiveSpace((Size)((newlength + 2L) * sizeof(tokenbyte)))) == NULL) return(ABORT);
	for(i=j=ZERO; i < length; i+=2L) {
		m = (**pp_a)[i]; q = (**pp_a)[i+1];
		if(m == T1 && (**pp_a)[i+2] == T1) {
			if((n = IntegerSilence(*pp_a,i)) > 0) {
				(*p_b)[j++] = T3; (*p_b)[j++] = 1;	// '-'
				for(n--; n > 0; n--) {
					(*p_b)[j++] = T3; (*p_b)[j++] = 0;	// '_'
					}
				}
			else {
				(*p_b)[j++] = m; (*p_b)[j++] = q;
				(*p_b)[j++] = (**pp_a)[i+2]; (*p_b)[j++] = (**pp_a)[i+3];
				}
			i += 2L; continue;
			}
		(*p_b)[j++] = m; (*p_b)[j++] = q;
		}
	if(MyGetHandleSize((Handle)*pp_a) < (Size)(j * sizeof(tokenbyte))) {
		if(MySetHandleSize((Handle*)pp_a,(Size)(j * sizeof(tokenbyte))) != OK) {
			MyDisposeHandle((Handle*)&p_b);
			return(ABORT);
			}
		}
	for(i=ZERO; i < j; i++) (**pp_a)[i] = (*p_b)[i];
	MyDisposeHandle((Handle*)&p_b);
	return(OK);
	}


long IntegerSilence(tokenbyte **p_a,unsigned long i) {
// Returns the value of the number starting at (*p_a)[i] if it is an integer silence, otherwise 0
	tokenbyte q;
	long n;

	if(i >= 2L && (*p_a)[i-2] == T0 && ((q=(*p_a)[i-1]) == 11 || q == 21 || q == 24 || q == 25)) return(0L);	// After '/', '*', '**' or '\'
	if((*p_a)[i+4] == T0 && ((q=(*p_a)[i+5]) == 11 || q == 14)) return(0L); // Followed by '/' or ','
	n = ((long) TOKBASE * (*p_a)[i+1]) + (*p_a)[i+3];
	if(n < 1L || n > 1000L) return(0L);
	return(n);
	}


int WriteTemplate(t_gram* p_gram,int w,tokenbyte ***pp_a) {
	unsigned long i;
	tokenbyte m,p;
	int foundspeed,foundscaling,setting_section;
	long speed;
	char line[MAXLIN];

	if(pp_a == NULL || (*pp_a) == NULL || (**pp_a) == NULL) {
		BPPrintMessage(0,odError,"=> Err. WriteTemplate(). pp_a == NULL || (*pp_a) == NULL || (**pp_a) == NULL");
		return(OK);
		}
	foundspeed = foundscaling = FALSE; speed = 1L; setting_section = TRUE;
	TemplateNumber++;
	my_sprintf(Message,"[%ld] ",TemplateNumber);
	Print(w,Message);
	for(i=ZERO; ; i+=2L) {
		m = (**pp_a)[i]; p = (**pp_a)[i+1];
		if(m == TEND && p == TEND) break;
		if(m != T1 && (m != T0 || p != 3)) setting_section = FALSE;
		if(m == T1 || (m == T0 && (p == 3 || p == 11))) foundspeed = TRUE;
		if(m == T0 && (p == 21 || p == 24)) {
			foundscaling = TRUE;	// '*' or '**'
			goto TAKEIT;
			}
		if(!foundscaling && !setting_section) {
			foundscaling = TRUE;
		//	Print(w,"*1");
			}
		if(m == T0 && (p == 11 || p == 25)) {
			foundspeed = TRUE;	// '/' or '\'
			}
		if(!foundspeed && !setting_section) {
			foundspeed = TRUE;
		//	Print(w,"/1 ");
			}
TAKEIT:
		switch(m) {
			case T0:
				if(p < MAXCODE2) {
					line[0] = Code[p];
					line[1] = '\0';
					Print(w,line);
					}
				break;
			case T1:	// Number
				my_sprintf(line,"%.0f",(double)(((double)TOKBASE * p) + (**pp_a)[i+3]));
				Print(w,line);
				if((**pp_a)[i+4] != T0 || (**pp_a)[i+5] != 11) // Not followed by '/' of a fractional silence 2026-11-10
					Print(w," ");
				i += 2;
				break;
			case T2:	// Parenthesis marker
				my_sprintf(line,"@%ld ",(long)p);
				Print(w,line); break;
			case T3:	// Sound-object
			case T25:	// Simple note
			case T7:	// Out-time object
				Print(w,"_"); break;
			case T5:	// Homomorphism
				if(p < Jhomo) {
					my_sprintf(line," %s ",*((*p_Homo)[p]));
					Print(w,line);
					}
				break;
			case T9:	// Time pattern
				my_sprintf(line," %s ",*((*p_Patt)[p]));
				Print(w,line); break;
			case T43:	// _tempo
				if(p < 0) my_sprintf(line," %s(K%ld/",*((*p_PerformanceControl)[61]),(long)-p); // 2026-12-11 _tempo(Kx/n)
				else my_sprintf(line," %s(%ld/",*((*p_PerformanceControl)[61]),(long)p);
				Print(w,line);
				i += 2L;
				m = (**pp_a)[i];
				p = (**pp_a)[i+1];
				if(p < 0) my_sprintf(line,"K%ld)",(long)-p); // 2026-12-11 _tempo(n/Kx)
				else my_sprintf(line,"%ld)",(long)p);
				Print(w,line);
				break;
			}
		}
	Print(w,"\n");
	p_gram->hasTEMP = TRUE;
	return(OK);
	}


int ReadTemplate(int w,long pos,long *p_posend,tokenbyte ***pp_a,long posmax,int *p_i) {
	int i,j,jj,l,n,lmax;
	long im,u,v;
	unsigned long k;
	char c,d,*p,**qq,**h;
	tokenbyte **ptr;
	KeyNumberMap map;

	BP_NOT_USED(posmax);
	(*p_posend) = pos;
	if(*pp_a == NULL) {
		BPPrintMessage(0,odError,"=> Err. ReadTemplate(). *pp_a = NULL");
		return(ABORT);
		}
	if(pos >= GetTextLength(w)) return(MISSED); // End of text: the list of templates may lack its terminating line '-----' 2026-11-10
	h = WindowTextHandle(TEH[w]);
	im = (long) MyGetHandleSize((Handle)*pp_a);
	im = (long) (im / sizeof(tokenbyte)) - 6L;
	for(i=0; (c=GetTextChar(w,pos)) != '\r' && c != '\n' && c != '\0'; pos++) {
		if(MySpace(c)) continue;
		if(c == '[') {
			(*p_i) = 0;
			while((c=GetTextChar(w,++pos)) != ']') {
				if(c == '\0' || c == '\n' || c == '\r') return(MISSED);
				c -= '0';
				if(c < 0 || c > 9) {
					BPPrintMessage(0,odError,"=> Err. ReadTemplate(). Wrong number");
					c = 0;
					}
				*p_i = *p_i * 10 + c;
				}
		//	BPPrintMessage(0,odInfo,"pos = %ld (%d) ",pos,(*p_i));
		//	continue;
			}
		// BPPrintMessage(0,odInfo,"%c",c);
		if(i > im) {
			if(ThreeOverTwo(&im) != OK) {
				BPPrintMessage(0,odError,"=> Err. ReadTemplate(). Can't resize");
				return(ABORT);
				}
			ptr = *pp_a;
			if((ptr = (tokenbyte**) IncreaseSpace((Handle)ptr)) == NULL) return(ABORT);
			*pp_a = ptr;
			}
		if(c == '@') {	// Bracket marker
			j = 0;
			while(!MySpace(c=GetTextChar(w,++pos))) {
				c = c - '0';
				if(c < 0 || c > 9) {
					BPPrintMessage(0,odError,"=> Err. ReadTemplate(). Not digit"); return(MISSED);
					}
				j = 10 * j + c;
				}
			(**pp_a)[i++] = T2;
			(**pp_a)[i++] = (tokenbyte) j; continue;
			}
		
		if(c == '_') {
			if(isalpha(GetTextChar(w,pos+1))) {
				// Look for tool or performance control
				p = &((*h)[pos]);
				j = GetPerformanceControl(&p,0,&n,NO,&u,&v,&map);
				// BPPrintMessage(0,odInfo,"@ GetPerformanceControl() c == '_', n = %d\n",n);
				if(j == 61) {	// _tempo
					(**pp_a)[i++] = T43; (**pp_a)[i++] = (tokenbyte) u;
					(**pp_a)[i++] = T43; (**pp_a)[i++] = (tokenbyte) v;
					while((c=GetTextChar(w,pos)) != ')' && c != '\0') pos++;
					continue;
					}
				}
			(**pp_a)[i++] = T3;	// '_'
			(**pp_a)[i++] = (tokenbyte) 0; continue;
			}
		
		 if(c == '-') {	// Separating line below templates
			 return(MISSED);
			 }
	
		if(c == '*') {
			if(isdigit(d=GetTextChar(w,pos+1))) {
				(**pp_a)[i++] = T0;		// scaling up '*'
				(**pp_a)[i++] = (tokenbyte) 21;
				continue;
				}
			if(d == '*' && isdigit(GetTextChar(w,pos+2))) {
				(**pp_a)[i++] = T0;		// scaling down '**'
				(**pp_a)[i++] = (tokenbyte) 24;
				pos++;
				continue;
				}
			}
		
		// Look for homomorphism
		MyLock(NO,(Handle) h);
		for(j=lmax=0; j < Jhomo; j++) {
			p = &((*h)[pos]);
			qq = (*p_Homo)[j];
			l = MyHandleLen(qq);
			if(Match(TRUE,&p,qq,l) && l > lmax) {
				lmax = l; jj = j;
				}
			}
		MyUnlock((Handle) h);
		if(lmax  > 0) {
			(**pp_a)[i++] = T5; (**pp_a)[i++] = (tokenbyte) jj;
			pos += (lmax - 1);
			continue;
			}
		
		// Look for code
		if((j=FindCode(c)) != -1) {
			(**pp_a)[i++] = T0;
			(**pp_a)[i++] = (tokenbyte) j;
			continue;
			}
	
		// Look for number
		c -= '0'; k = ZERO;
		if(c >= 0 && c <= 9) {
			do {
				k = (10L * k) + c;
				c = GetTextChar(w,++pos) - '0';
				}
			while(c >= 0 && c <= 9);
			(**pp_a)[i++] = T1;
			(**pp_a)[i++] = (tokenbyte) ((k - (k % TOKBASE)) / TOKBASE);
			(**pp_a)[i++] = T1;
			(**pp_a)[i++] = (tokenbyte) (k % TOKBASE);
			pos--;
			continue;
			}
				
		// Look for time pattern
		MyLock(NO,(Handle) h);
		for(j=lmax=0; j < Jpatt; j++) {
			p = &((*h)[pos]);
			qq = (*p_Patt)[j];
			l = MyHandleLen(qq);
			if(Match(TRUE,&p,qq,l) && l > lmax) {
				lmax = l; jj = j;
				}
			}
		MyUnlock((Handle) h);
		if(lmax  > 0) {
			(**pp_a)[i++] = T9; (**pp_a)[i++] = (tokenbyte) jj;
			pos += (lmax - 1);
			continue;
			}
		}
	(**pp_a)[i++] = (tokenbyte) TEND; (**pp_a)[i++] = (tokenbyte) TEND;
	(*p_posend) = pos + 1;
	// BPPrintMessage(0,odInfo,"\n@@@ End reading template, posend = %ld\n",(*p_posend));
	return(OK);
	}


int DeleteTemplates(void) {
	int separator,gap;
	long pos,pos1,posmax;
	char **p_line;

	pos = pos1 = ZERO;
	posmax = GetTextLength(wGrammar);
	while(posmax > 0 && GetTextChar(wGrammar,posmax-1) == '\r') posmax--;
	separator = TRUE;
	p_line = NULL;
	while(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) == OK) {
		if((*p_line)[0] == '\0') {
			pos1 = pos; continue;
			}
		if(Mystrcmp(p_line,"DATA:") == 0) goto SORTIR;
		if(Mystrcmp(p_line,"COMMENT:") == 0) goto SORTIR;
		if(Mystrcmp(p_line,"TEMPLATES:") == 0) {
			do {
				if(ReadLine(NO,YES,wGrammar,&pos,posmax,&p_line,&gap) != OK) goto SORTIR;
				if((*p_line)[0] == '\0') continue;
				}
			while((*p_line)[0] != '-' || (*p_line)[1] != '-');
			pos1--;
			SetSelect(pos1,pos,TEH[wGrammar]);
			TextDelete(wGrammar);
			goto SORTIR;
			}
		if((*p_line)[0] == '-' && (*p_line)[1] == '-') separator = TRUE;
		else separator = FALSE;
		pos1 = pos;
		}
	pos1 = posmax;

SORTIR:
	MyDisposeHandle((Handle*)&p_line);
	SetSelect(pos1,pos1,TEH[wGrammar]);
	if(!separator) {
		strcpy(Message,"\n------------");
		Print(wGrammar,Message);
		pos1 += strlen(Message);
		}
	Print(wGrammar,"\nTEMPLATES:\n------------\n");
	strcpy(Message,"\nTEMPLATES:\n");
	pos1 += strlen(Message);
	SetSelect(pos1,pos1,TEH[wGrammar]);
	ShowSelect(CENTRE,wGrammar);

END:
	return(OK);
	}


int AnalyzeBuffer(tokenbyte ***pp_a,int learn,int templates,int all,long pos,int *p_result,
	char *remark) {
// Analyze item in a[]
// 'pos' is position of first template considered in grammar window
	int repeat,r;
	long lengthA;

	ComputeOn++;
	FirstTime = InitThere = FALSE;
	lengthA = LengthOf(pp_a);
	repeat = FALSE; r = OK;
	if(lengthA == ZERO) goto QUIT;
	do {
		r = Analyze(pp_a,&lengthA,&repeat,learn,templates,all,pos,p_result,remark);
		}
	while(repeat == TRUE && r == OK);

	QUIT:
	ComputeOn--;
	return(r);
	}


int Analyze(tokenbyte ***pp_a,long *p_lengthA,int *p_repeat,int learn,int templates,int all,long pos,int *p_result,char *remark) {
// pos = position of first template considered in grammar window
	int i,itemp,r,igram,finish,again,foundone,good,hasperiods,success,datamode,ifunc,hastabs;
	long posend,lastbyte, posmax;
	tokenbyte m,p,**p_b,***pp_b,**p_c,***pp_c,**p_d,***pp_d;
	double maxseqapprox;
	UInt64 time_end_compute;

	ProduceStackDepth = itemp = 0; posend = pos; foundone = good = again = FALSE;
	p_b = p_c = p_d = NULL;
	pp_b = &p_b; pp_c = &p_c; pp_d = &p_d;

	r = OK; (*p_result) = ABORT;
	success = FALSE;
	Step = 0;

	lastbyte = GetTextLength(wTrace);
	posmax = GetTextLength(wGrammar) - 1;
	SetSelect(lastbyte,lastbyte,TEH[wTrace]);
	if(remark[0] == '\0') my_sprintf(LineBuff,"");
	else my_sprintf(LineBuff,"[%s] ",remark);

	ClearMarkers(pp_a,FALSE); // 2026-04-17

	if(((all && templates) || DisplayProduce)) {
		if(remark[0] == '\0') {
			BPPrintMessage(0,odInfo,"▶︎ Analyzing item\n");
	/*		if((r=PrintArg(FALSE,FALSE,TRUE,FALSE,FALSE,FALSE,stdout,wData,pp_Scrap,pp_a)) != OK)
				return(r);
			BPPrintMessage(0,odInfo,"\n"); */
			}
		else {
			BPPrintMessage(0,odError,"▶︎ Analyzing item [%s]\n",remark);
			}
		if(StepProduce) {
			r = InterruptCompute(-1,&Gram,*p_repeat,-1,ANAL);
			if(r != OK) return(r);
			}
		}
	BufferSize = MAXDISPL;
	if(*pp_a == NULL) {
		BPPrintMessage(0,odError,"=> Err. Analyze(). *pp_a = NULL");
		return(ABORT);
		}

	if(templates) {
		if((*pp_d = (tokenbyte**) GiveSpace((Size)MyGetHandleSize((Handle)*pp_a))) == NULL) {
			return(ABORT);
			}
		if(CopyBuf(pp_a,pp_d) == ABORT) {
			r = ABORT; goto END;
			}
		
		if(FoundPeriod(pp_a) || HasStructure(*pp_a)) {
			if((r=PolyMake(pp_a,&maxseqapprox,NO)) == ABORT || r == EXIT) {
				goto END;
				}
			if(r != OK) {
				r = MISSED; goto END;
				}
			}
		}

	if((*pp_c = (tokenbyte**) GiveSpace((Size)MyGetHandleSize((Handle)*pp_a))) == NULL) {
		return(ABORT);
		}
	if(CopyBuf(pp_a,pp_c) == ABORT) {
		r = ABORT; goto END;
		}

NEXTTEMPLATE:
	if(CopyBuf(pp_c,pp_a) == ABORT) {
		r = ABORT; goto END;
		}
	if(templates) {
		// BPPrintMessage(1,odInfo,"@@@ Templates\n");
		pos = posend;
		if((*pp_b = (tokenbyte**)
			GiveSpace((Size) MAXDISPL * sizeof(tokenbyte))) == NULL) {
			r = ABORT; goto END;
			}
		// BPPrintMessage(1,odInfo,"@@@ Template  pos = %ld, itemp = %d\n",pos,itemp);
		if(ReadTemplate(wGrammar,pos,&posend,pp_b,posmax,&itemp) != OK) {
			(*p_result) = MISSED;
			if(!foundone) {
		/*		BPPrintMessage(1,odInfo,"Item matched no template...\n");
				if(FALSE && StepProduce) {
					r = InterruptCompute(-1,&Gram,*p_repeat,-1,ANAL);
					if(r != OK) {
						MyDisposeHandle((Handle*)pp_b);
						goto END;
						}
					} */
				BPPrintMessage(1,odInfo,"Item %s matched no template ❌\n",LineBuff);
				}
			else if(good) *p_result = OK;
			MyDisposeHandle((Handle*)pp_b);
		/*	if(!all) r = MISSED;
			else */ r = OK;
			goto END;
			}
	//	BPPrintMessage(1,odInfo,"Template [%d] has been read\n",itemp);
		if(TraceDetail) {
			if(itemp == 1) Print(wTrace,"\n");
			Print(wTrace,"Trying template [%d]\n",(itemp));
			}
		hasperiods = FoundPeriod(pp_b);
		if((r = MatchTemplate(pp_a,pp_b)) != OK) {
			if(TraceDetail) Print(wTrace,"Missed this template\n");
			MyDisposeHandle((Handle*)pp_b);
			if(r == ABORT || r == EXIT) goto END;
			goto NEXTTEMPLATE;
			}
		if(hasperiods) {
			if(CopyBuf(pp_d,pp_a) == ABORT) {
				MyDisposeHandle((Handle*)pp_b);
				r = ABORT; goto END;
				}
			}
		else if(CopyBuf(pp_b,pp_a) == ABORT) {
			MyDisposeHandle((Handle*)pp_b);
			r = ABORT; goto END;
			}
		MyDisposeHandle((Handle*)pp_b);
		foundone = TRUE;
		if(!TraceDetail && (ScriptExecOn || all || DisplayProduce)) {
			lastbyte = GetTextLength(wTrace);
			SetSelect(lastbyte,lastbyte,TEH[wTrace]);
			if(FALSE && DisplayProduce) {
				BPPrintMessage(0,odError,"Item matched template [%ld], yielding:\n",(long)itemp);
				if((r=PrintArg(FALSE,FALSE,TRUE,FALSE,FALSE,FALSE,stdout,wData,pp_Scrap,pp_a)) != OK) goto END;
				BPPrintMessage(0,odError,"\n");
				}
			else {
				BPPrintMessage(0,odError,"👉 Item %s matched template [%ld]\n",LineBuff,(long)itemp);
				my_sprintf(Message,"\n==== Item %s matched template [%ld] ====\n",LineBuff,(long)itemp);
				if(TraceProduce) Print(wTrace,Message);
				}
			}
		if(StepProduce) {
			r = InterruptCompute(-1,&Gram,*p_repeat,-1,ANAL);
			if(r != OK) goto END;
			}
		}
	// ClearMarkers(pp_a); 2026-04-17

	time_end_compute = 0L;
	if(learn) {
		ResetRuleWeights(&Gram,1); // rule.w = 0
		}
	for(igram=Gram.number_gram; igram >= 1; igram--) {
		PleaseWait();
		finish = FALSE;
		r = ComputeInGram(pp_a,&Gram,igram,0,p_lengthA,&finish,p_repeat,ANAL,learn,&i,&i,time_end_compute);
		if(r == MISSED) break;
		if(r == FINISH) continue;
		if(finish) {
			if((r = ShowItem(FALSE,pp_a,(*p_repeat),ANAL,FALSE))
				== ENDREPEAT || r == ABORT || r == EXIT) {
				goto END;
				}
			StepProduce = DisplayProduce = TRUE;
			PlanProduce = TraceProduce = finish - 1;
			}
		if(r == ABORT || r == EXIT) goto END;
		if((r == BACKTRACK || r == AGAIN)  && p_MemGram != NULL) {
			igram = (*p_MemGram)[ProduceStackIndex];
			igram++; continue;
			}
	/*	if(StepGrammars && !StepProduce) {
			r = InterruptCompute(igram,&Gram,*p_repeat,-1,ANAL);
			if(r != OK) goto END;
			} */
		}
	for(i=0; ; i+=2) {
		m = (**pp_a)[i]; p = (**pp_a)[i+1];
		if(m == TEND && p == TEND) goto NEXTTEMPLATE;
		// Skip speed markers
		if(m == T0) {
			switch(p) {
				case 11:
				case 21:
				case 24:
				case 25:
					continue;
					break;
				}
			}
		if(m == T1) continue;
		break;
		}
	
	if((**pp_a)[i] == T0 && (**pp_a)[i+1] == 10) { // 'S'
		if(learn) {
			ResetRuleWeights(&Gram,3); // rule.weight += rule.w
			}
		good = (*p_result) = success = YES;
		if(!templates) BPPrintMessage(0,odInfo,"Item %saccepted by grammar... ✅\n",LineBuff);
		else BPPrintMessage(0,odInfo,
			"Item %s matching template [%ld] accepted by grammar... ✅\n",LineBuff,(long)itemp);
		if(TraceDetail) {
			Print(wTrace,"success\n\n");
			Step++;
			}
		if(all && templates) goto NEXTTEMPLATE;
		}
	else {
		(*p_result) = MISSED;
		if(templates)
			BPPrintMessage(0,odInfo,"Item %s matching template [%ld] rejected by grammar... ❌\n",LineBuff,(long)itemp);
		else
			BPPrintMessage(0,odInfo,"Item %s rejected by grammar... ❌\n",LineBuff);
		if(TraceDetail) {
			if(Step == 0) Print(wTrace,"\n");
			Print(wTrace,"failure\n\n");
			Step++;
			}
		BPPrintMessage(0,odInfo,"Result of failed analysis:\n");
		if((r=PrintArg(FALSE,FALSE,TRUE,FALSE,FALSE,FALSE,stdout,wData,pp_Scrap,pp_a)) != OK) goto END;
		BPPrintMessage(0,odInfo,"\n");

		if(templates) goto NEXTTEMPLATE;
		if(learn) {
			r = MISSED; goto END;
			}
	//	if((r=InterruptCompute(-1,&Gram,FALSE,-1,ANAL)) != OK) goto END;
		}

	END:
/*	if(!success) BPPrintMessage(0,odInfo,"😢 No success in parsing!\n",LineBuff);
	ShowSelect(CENTRE,wTrace); */
	MyDisposeHandle((Handle*)pp_c);
	MyDisposeHandle((Handle*)pp_d);
	return(r);
	}


int MatchTemplate(tokenbyte ***pp_a,tokenbyte ***pp_b) {
// p_a is item without structure, p_b is template
// On normal exit p_a should have structure derived from template
	tokenbyte **p_c;
	double maxseqapprox;
	int r,hasperiods,ifunc,hastabs,datamode;

	r = OK;
	hasperiods = FALSE; p_c = NULL;
	// datamode = DisplayMode(pp_a,&ifunc,&hastabs);
	datamode = FALSE;
	if((hasperiods=FoundPeriod(pp_b) && !HasStructure(*pp_b))) {
		if((p_c=(tokenbyte**) GiveSpace((Size) MyGetHandleSize((Handle)*pp_b))) == NULL) {
			r = ABORT; goto QUIT;
			}
		if(CopyBuf(pp_b,&p_c) == ABORT) {
			r = ABORT; goto QUIT;
			}
		if((r=PolyMake(pp_b,&maxseqapprox,NO)) == ABORT || r == EXIT) {
			goto QUIT;
			}
		if(r != OK) {
			MyDisposeHandle((Handle*)&p_c);
			return(MISSED);
			}
		}
	r = PrintArg(datamode,TRUE,FALSE,FALSE,FALSE,TRUE,stdout,0,pp_a,pp_b);
	if(r == ABORT || r == EXIT) goto QUIT;
	if(r != OK) r = MISSED;
	if(hasperiods) {
	//	if(CopyBuf(&p_c,pp_b) == ABORT) r = ABORT;
		MyDisposeHandle((Handle*)&p_c);
		} 
		
	QUIT:
	return(r);
	}


int PrintWorkString(int expand,int w,int datamode,int ifunc,tokenbyte ***pp_a) {
	int r;
	tokenbyte **p_b,**p_played;
	double maxseqapprox;

	r = OK;
	p_played = NULL;
	if(WritePlayedNotes && w == OutputWindow) { // 2026-12-29
		if((r=ApplyPitchTools(pp_a,&p_played)) == ABORT) return(r);
		r = OK;
		if(p_played != NULL) pp_a = &p_played; // The item itself is not changed, as it may still be played
		}
#ifdef __BP3_WASM__
	expand = FALSE;
#endif
	if(expand && datamode && !ifunc) {
		if((p_b=(tokenbyte**) GiveSpace((Size) MyGetHandleSize((Handle)*pp_a))) == NULL) {
			r = ABORT; goto QUIT;
			}
		if(CopyBuf(pp_a,&p_b) == ABORT) {
			r = ABORT; goto QUIT;
			}
		if((r=PolyMake(pp_a,&maxseqapprox,NO)) == ABORT || r == EXIT) {
			MyDisposeHandle((Handle*)&p_b);
			goto QUIT;
			}
		if(r != OK) {
			if((r=CopyBuf(&p_b,pp_a)) != OK) goto QUIT;
			MyDisposeHandle((Handle*)&p_b);
			datamode = FALSE;
			}
		}
	// BPPrintMessage(1,odInfo,"@@ PrintWorkString() datamode = %d, ifunc = %d, stdout = %d, w = %d\n",datamode,ifunc,stdout,w);
	// datamode = TRUE;
	if((r = PrintArg(datamode,FALSE,1,datamode,ifunc,0,stdout,w,pp_Scrap,pp_a)) != OK) goto QUIT;
	if(expand && datamode && !ifunc) {
		if(CopyBuf(&p_b,pp_a) == ABORT) {
			r = ABORT; goto QUIT;
			}
		MyDisposeHandle((Handle*)&p_b);
		}
QUIT:
	if(p_played != NULL) MyDisposeHandle((Handle*)&p_played);
	return(r);
	}


int CopyWithSerialTools(tokenbyte ***pp_a,tokenbyte ***pp_b) {
	// 2026-12-29 Setting "Write notes as played": copy of the item without its structure (parentheses, homomorphisms), in which serial tools
	// (_retro, _rndseq, _ordseq, _rotate...) have been applied and removed, as PolyMake() does when the item is played.
	// The random sequence is resumed as it was, so that _rndseq gives the same order again when the item is played - by Claude
	unsigned long pos_init,ilimit,endprocess;
	long depthmem,indexmem;
	unsigned int state;
	int r,usedmem;
	long seedmem;

	if((*pp_b=(tokenbyte**) GiveSpace((Size) MyGetHandleSize((Handle)*pp_a))) == NULL) return(ABORT);
	if(PrintArg(FALSE,FALSE,FALSE,FALSE,FALSE,TRUE,stdout,wData,pp_b,pp_a) != OK) return(ABORT);
	pos_init = ilimit = endprocess = ZERO;
	state = bp3_rand_state(); seedmem = Seed; usedmem = UsedRandom;
	depthmem = ProduceStackDepth; indexmem = ProduceStackIndex;
	r = Zouleb(pp_b,&pos_init,0,0,FALSE,0,Infpos,NOSEED,&ilimit,&endprocess,FALSE);
	bp3_srand(state); Seed = seedmem; UsedRandom = usedmem;
	ProduceStackDepth = depthmem; ProduceStackIndex = indexmem;
	if(r != OK && r != STOP) return(ABORT);
	return(DeleteSerialTools(pp_b));
	}


int ApplyPitchTools(tokenbyte ***pp_a,tokenbyte ***pp_b) {
	// 2026-12-29 Setting "Write notes as played": makes a copy of the item in which serial tools are applied (CopyWithSerialTools()), _transpose() and _keyxpand() are removed
	// and each note is the one that is played. Values are nested, cumulated and ordered as in FillPhaseDiagram() (T26, T40, '{', ',' and '}')
	// and applied as in TransposeAndExpand() (MakeSound.c): change them together - by Claude
	// Redundant braces, most of which limited the scope of these controls, are then removed (also in an item without these controls).
	// (*pp_b) stays NULL if the result can't be written as notes: the item is then written unchanged.
	typedef struct {
		int trans,xpandkey,xpandval,transposefirst;
		} t_pitchtools;
	t_pitchtools *stack,curr;
	tokenbyte m,p,**p_c,**p_serial;
	unsigned long i,j;
	int key,newkey,level,maxlevel,active,found,serial,structure,variables,r,tied[128];
	double orgval;
	char line[MAXLIN];
	const char *reason;
	static int told = FALSE;

	serial = structure = variables = FALSE;
	for(i = ZERO; ; i += 2L) {
		m = (**pp_a)[i]; p = (**pp_a)[i+1];
		if(m == TEND && p == TEND) break;
		if((m == T12 && p >= 21 && p <= 24) || m == T39) serial = TRUE;
		if(m == T2 || m == T5) structure = TRUE;
		if(m == T4) variables = TRUE;
		}
	reason = NULL;
	p_serial = NULL;
	if(serial && variables) reason = "it contains serial tools and variables"; // The definition of a variable (glossary) may be several notes
	else if(serial || structure) {
		if(CopyWithSerialTools(pp_a,&p_serial) != OK) {
			if(p_serial != NULL) MyDisposeHandle((Handle*)&p_serial);
			return(ABORT);
			}
		pp_a = &p_serial;
		}

	level = maxlevel = found = 0;
	for(i = ZERO; ; i += 2L) {
		m = (**pp_a)[i]; p = (**pp_a)[i+1];
		if(m == TEND && p == TEND) break;
		if(m == T26 || m == T40) found = TRUE;
		if(m == T0 && (p == 12 || p == 22) && ++level > maxlevel) maxlevel = level;
		if(m == T0 && (p == 13 || p == 23)) level--;
		}
	if((p_c=(tokenbyte**) GiveSpace((Size)(i + 4L) * sizeof(tokenbyte))) == NULL) return(ABORT);
	if((stack=(t_pitchtools*) malloc((maxlevel + 1) * sizeof(t_pitchtools))) == NULL) {
		MyDisposeHandle((Handle*)&p_c);
		if(p_serial != NULL) MyDisposeHandle((Handle*)&p_serial);
		return(ABORT);
		}
	curr.trans = 0; curr.xpandkey = -1; curr.xpandval = 0; curr.transposefirst = TRUE;
	stack[0] = curr;
	for(key = 0; key < 128; key++) tied[key] = -1;
	level = 0;
	for(i = j = ZERO; reason == NULL; i += 2L) {
		m = (**pp_a)[i]; p = (**pp_a)[i+1];
		if(m == TEND && p == TEND) break;
		if(m == T26) {	// _transpose(), added to the value of the enclosing expression
			curr.trans = stack[level].trans + p;
			curr.transposefirst = TRUE;
			continue;
			}
		if(m == T40) {	// _keyxpand(), multiplied by the value of the enclosing expression if the centre is the same
			curr.xpandkey = p % MAXSTRINGCONSTANTS;
			curr.xpandval = (p - curr.xpandkey) / MAXSTRINGCONSTANTS;
			if(curr.xpandkey == stack[level].xpandkey) {
				orgval = (*p_NumberConstant)[stack[level].xpandval];
				my_sprintf(line,"%.4f",orgval * (*p_NumberConstant)[curr.xpandval]);
				if((r=FixNumberConstant(line)) < 0) {
					free(stack);
					MyDisposeHandle((Handle*)&p_c);
					if(p_serial != NULL) MyDisposeHandle((Handle*)&p_serial);
					return(ABORT);
					}
				curr.xpandval = r;
				}
			curr.transposefirst = FALSE;
			continue;
			}
		active = (curr.trans != 0 || curr.xpandkey > -1);
		switch(m) {
			case T0:
				if(p == 12 || p == 22) stack[++level] = curr;
				else if(p == 13 || p == 23) {
					if(level > 0) curr = stack[level--];
					else reason = "serial tools make its braces unbalanced";
					}
				else if(p == 14) curr = stack[level];
				break;
			case T3:
			case T47:
			case T7:
			case T25:
				if(m == T25 || p >= 16384) {
					key = (m == T25) ? p : (p - 16384);
					if(key < 0 || key > 127) break;
					newkey = key;
					if(active && key > 0) { // As in MakeSound(), note 25
						if(curr.transposefirst) TransposeKey(&newkey,curr.trans);
						newkey = ExpandKey(newkey,(short)curr.xpandkey,(short)curr.xpandval);
						if(!curr.transposefirst) TransposeKey(&newkey,curr.trans);
						}
					// A tied note is played with the values found at its start
					if(i >= 2L && (**pp_a)[i-2] == T0 && (**pp_a)[i-1] == 19 && tied[key] >= 0) {
						newkey = tied[key];
						tied[key] = -1;
						}
					if((**pp_a)[i+2] == T0 && (**pp_a)[i+3] == 18) tied[key] = newkey;
					p += newkey - key;
					}
				else if(p > 1 && active && (p >= Jbol || p_OkTransp == NULL || p_OkMap == NULL || (*p_OkTransp)[p] || (*p_OkMap)[p]))
					reason = "sound-objects are transposed or expanded";
				break;
			case T4:
				if(active) reason = "variables are transposed or expanded";
				break;
			case T5:
				reason = "it contains homomorphisms";
				break;
			case T12:
				if(p >= 21 && p <= 24) continue;	// _randomize, no longer useful, and tools that DeleteSerialTools() leaves when several follow each other
				if(p == 28) continue;	// _transposefixed
				if(p == 29 || p == 30) reason = "_transposecont or _transposestep makes transpositions depend on time";
				break;
			}
		if(m == T39) continue;	// _rotate, same reason
		if(m == T0 && (p == 13 || p == 14 || p == 23) && (j == ZERO || ((*p_c)[j-2] == T0 && ((*p_c)[j-1] == 12 || (*p_c)[j-1] == 14 || (*p_c)[j-1] == 22))))
			reason = "a field of an expression would be empty";
		if(reason != NULL) break;
		(*p_c)[j++] = m; (*p_c)[j++] = p;
		}
	if(reason == NULL && level != 0) reason = "serial tools make its braces unbalanced"; // Seen only with tools at the end of a field
	free(stack);
	if(p_serial != NULL) MyDisposeHandle((Handle*)&p_serial);
	if(reason != NULL) {
		if((found || serial) && !told) BPPrintMessage(0,odWarning,"=> Setting « Write notes as played » is ignored for this item, because %s\n",reason);
		if(found || serial) told = TRUE;
		MyDisposeHandle((Handle*)&p_c);
		return(OK);
		}
	(*p_c)[j++] = TEND; (*p_c)[j++] = TEND;
	if(RemoveRedundantBraces(&p_c,maxlevel) != OK) {
		MyDisposeHandle((Handle*)&p_c);
		return(ABORT);
		}
	(*pp_b) = p_c;
	return(OK);
	}


int RemoveRedundantBraces(tokenbyte ***pp_a,int maxlevel) {
	// 2026-12-29 Setting "Write notes as played": removes the braces of an expression that is the whole content of a field,
	// e.g. {{{A B}}} -> {A B}, {{A,B}} -> {A,B} and {{A B},C} -> {A B,C}, so that durations and the scope of controls are unchanged.
	// Not {{A,B},C}, nor {{_rest A},B C}, whose undetermined rest would get its duration from another field,
	// nor {A B,{_tempo(3/2) C}}, since a tempo in a field changes the durations relative to the other fields - by Claude
	typedef struct {
		unsigned long start;	// position of '{'
		int fields,keep,marked,alone;	// number of fields; undetermined rest, tempo or number found; tempo marker found; TRUE if '{' starts a field
		} t_brace;
	t_brace *stack;
	tokenbyte m,p,mm,pp;
	unsigned long i,j;
	int level,changed,remove,marker,k;

	if((stack=(t_brace*) malloc((maxlevel + 1) * sizeof(t_brace))) == NULL) return(ABORT);
	do {
		changed = FALSE;
		level = 0;
		for(i = ZERO; ; i += 2L) {
			m = (**pp_a)[i]; p = (**pp_a)[i+1];
			if(m == TEND && p == TEND) break;
			if(m == T43 && level > 0) stack[level].keep = TRUE;	// _tempo()
			marker = (m == T0 && (p == 11 || p == 21 || p == 24 || p == 25));
			if(m == T1 || marker) {
				// A number or a tempo marker (e.g. /2) also fixes the durations of the enclosing fields ("Conflicting field duration").
				// Braces containing a tempo marker are never removed
				for(k = 1; k <= level; k++) {
					stack[k].keep = TRUE;
					if(marker) stack[k].marked = TRUE;
					}
				}
			if(m != T0) continue;
			if(p == 12 || p == 22) {
				if(++level > maxlevel) break;
				stack[level].start = i;
				stack[level].fields = 1;
				stack[level].keep = stack[level].marked = FALSE;
				stack[level].alone = (level > 1 && (**pp_a)[i-2] == T0
					&& ((**pp_a)[i-1] == 12 || (**pp_a)[i-1] == 22 || (**pp_a)[i-1] == 14));
				}
			else if(p == 14 && level > 0) stack[level].fields++;
			else if(p == 17 && level > 0) stack[level].keep = TRUE;	// _rest
			else if((p == 13 || p == 23) && level > 0) {
				remove = FALSE;
				mm = (**pp_a)[i+2]; pp = (**pp_a)[i+3];
				if(stack[level].alone && !stack[level].marked && mm == T0) {
					if(pp == 13 || pp == 23)
						remove = (stack[level-1].fields == 1 || (stack[level].fields == 1 && !stack[level].keep));
					else if(pp == 14)
						remove = (stack[level].fields == 1 && !stack[level].keep);
					}
				if(remove) {	// Marked with T0 0, which is not used by any symbol
					(**pp_a)[stack[level].start+1] = 0;
					(**pp_a)[i+1] = 0;
					changed = TRUE;
					if(stack[level-1].fields == 1) {	// Its content is now that of the enclosing expression
						stack[level-1].fields = stack[level].fields;
						stack[level-1].keep = stack[level].keep;
						}
					}
				level--;
				}
			}
		if(changed) {
			for(i = j = ZERO; ; i += 2L) {
				m = (**pp_a)[i]; p = (**pp_a)[i+1];
				if(m == T0 && p == 0) continue;
				(**pp_a)[j++] = m; (**pp_a)[j++] = p;
				if(m == TEND && p == TEND) break;
				}
			}
		} while(changed);
	free(stack);
	return(OK);
	}


int CheckItemProduced(t_gram *p_gram,int igram,tokenbyte ***pp_a,long *p_length,
	int template,int mode,int force)  {
	int j,sign,result,r,datamode,ifunc,hastabs;
	unsigned long i,imax;
	long count;
	OSErr io;
	char c,buffer[2];
	result = OK;
	if(force || template || NoVariable(pp_a)) {
		datamode = DisplayMode(pp_a,&ifunc,&hastabs);
		/* if(datamode && !ifunc && !template) {
			if((result=PolyMake(pp_a,&maxseqapprox)) == ABORT || result == EXIT) {
				goto END;
				}
			} */
		(*p_length) = LengthOf(pp_a);
		if(trace_produce_all) BPPrintMessage(1,odInfo,"OK template\n");
		if(template) {
			result = MakeTemplate(pp_a);
			if(result != OK) return(result);
			}
		ResetDone = ifunc = FALSE;
		OkShowExpand = FALSE;
		if(template) {
		//	BPPrintMessage(1,odInfo,"@ OutFileName = %s\n",OutFileName);
			r = check_and_remove_duplicate_last_line(OutFileName,FALSE);
			WriteTemplate(p_gram,wData,pp_a);
			}
		else {
		/*	if((*(p_gram->p_subgram))[igram].destru) {
				if((result=Destroy(pp_a)) != OK) goto END;
				} */
			if((result=Destroy(pp_a)) != OK) goto END;
			(*p_length) = LengthOf(pp_a);
			SeparateItems();
			if((result = PrintWorkString(FALSE,OutputWindow,FALSE,ifunc,pp_a)) != OK) goto END;
			Print(OutputWindow,"\n");
			r = check_and_remove_duplicate_last_line(OutFileName,TRUE);
		//	if(SplitLines) Print(OutputWindow,"\n");
			if(trace_produce_all) BPPrintMessage(1,odInfo,"???\n");
			if(r) {
				ItemNumber++;
				if(TraceProduce && !TraceDetail) Print(wTrace,"\n\n");
				if(trace_produce_all) BPPrintMessage(1,odInfo,"*** %d\n",ItemNumber);
				if(!template && (rtMIDI || OutCsound || WriteMIDIfile || EventListOn)) {
					if(trace_produce_all) 
						BPPrintMessage(1,odInfo,"Play #%d\n",ItemNumber);
					result = PlayBuffer(pp_a,NO);
					}
				}
		//	BPPrintMessage(1,odInfo,"@@@ ItemNumber = %d, MaxItemsProduce = %d\n",ItemNumber,MaxItemsProduce);
			if(ItemNumber >= MaxItemsProduce) {
				BPPrintMessage(1,odInfo,"%ld items have been produced, as per the limit in settings.\n",(long)ItemNumber);
				result = ABORT;
				goto END;
				}
			}
		}
END:
	return(result);
	}

static const char *skip_index_prefix(const char *s) {
	if(s == NULL) return NULL;
	if(*s == '[') {
		const char *p = s + 1;
		while (isdigit((unsigned char)*p)) {
			p++;
			}
		if(*p == ']') {
			p++;
			while (*p == ' ' || *p == '\t') p++;
			return p;
			}
		}
	return s;
	}

static void ReattachProdItemsFile(const char *filename) {
	// 2026-11-06 outPtr was closed. Reopen it and update every copy of the
	// old FILE* (output options and display destination), otherwise they point
	// to a freed stream: writing to it crashes and the final close frees it twice.
	outPtr = fopen(filename, "a");
	gOptions.outputFiles[ofiProdItems].fout = outPtr;
	gOptions.outputFiles[ofiProdItems].isOpen = (outPtr != NULL);
	SetOutputDestinations(odDisplay, outPtr);
	}

void SeparateItems(void) {
	// 2026-12-26 Called before writing an item to the output file (option -o): an empty line separates it from the item before,
	// since consecutive lines of a data project belong to the same item (JoinItemLines()). Nothing before the first item nor after the last one.
	// Without an output file, items are displayed as before, with an empty line after each if "Add lines between items" (SplitLines) is set - by Claude
	if(outPtr == NULL) return;
	fseek(outPtr,0L,SEEK_END); // The position is not reliable after fopen(...,"a")
	if(ftell(outPtr) > 0L) fputc('\n',outPtr);
	}

int check_and_remove_duplicate_last_line(const char *filename,int separate) {
	// separate: the file contains items separated by empty lines (2026-12-26), otherwise templates
	int result = TRUE;
	int out_ptr_ok;

	out_ptr_ok = FALSE;
	if(outPtr) {
		out_ptr_ok = TRUE;
		fflush(outPtr);
		fclose(outPtr);
		outPtr = NULL;
		}
	// else return FALSE;
	FILE *file = my_fopen(1, filename,"r");
	if(file == NULL) {
		BPPrintMessage(1,odError,"=> Error opening %s\n",filename);
		if(out_ptr_ok) ReattachProdItemsFile(filename);
		return FALSE;
		}
	char *lines[1000];
	int line_count = 0;
	char buffer[5000];
	int unfinished = FALSE; // 2026-12-26 A line longer than the buffer is read in several pieces, formerly written as several lines
	while (fgets(buffer, sizeof(buffer), file) != NULL) {
		size_t size = strlen(buffer);
		int endofline = (size > 0 && buffer[size - 1] == '\n');
		remove_trailing_newline(buffer);
		if(unfinished) {
			char *longer = realloc(lines[line_count - 1],strlen(lines[line_count - 1]) + strlen(buffer) + 1);
			if(longer == NULL) {
				fclose(file);
				if(out_ptr_ok) ReattachProdItemsFile(filename);
				return FALSE;
				}
			strcat(longer,buffer);
			lines[line_count - 1] = longer;
			unfinished = !endofline;
			continue;
			}
		if(separate && buffer[0] == '\0') continue;
		if(line_count >= 1000) {
			fclose(file);
			if(out_ptr_ok) ReattachProdItemsFile(filename);
			return FALSE;
			}
		lines[line_count] = strdup(buffer);
		if(lines[line_count] == NULL) {
			fclose(file);
			if(out_ptr_ok) ReattachProdItemsFile(filename);
			return FALSE;
			}
		line_count++;
		unfinished = !endofline;
		}
	fclose(file);
	int is_duplicate = 0;
	if(line_count > 1) {
		const char* last = skip_index_prefix(lines[line_count - 1]);
	//	if(strlen(last) == 0) last = skip_index_prefix(lines[line_count - 2]);
		for (int i = 0; i < line_count - 1; i++) {
			const char* cur = skip_index_prefix(lines[i]);
		//	if(cur != NULL && strlen(cur) == 0) continue;
		//    BPPrintMessage(1, odError, "COMPARE: <%s> vs <%s>\n", cur, last);
			if(strcmp(cur, last) == 0) {
				is_duplicate = 1;
				break;
				}
			}
		}
	if(is_duplicate) {
		free(lines[line_count - 1]);
		line_count--;
		TemplateNumber--;
		result = FALSE;
		}
	file = my_fopen(1, filename, "wb");
		if(file == NULL) {
			if(out_ptr_ok) ReattachProdItemsFile(filename);
			return FALSE;
			}
	for (int i = 0; i < line_count; i++) {
		if(separate && i > 0) fprintf(file, "\n");
		fprintf(file, "%s\n", lines[i]);
		free(lines[i]);
		}
	fclose(file);
//    if(out_ptr_ok) outPtr = fopen(filename, "a"); 2026-11-06
	if(out_ptr_ok) ReattachProdItemsFile(filename);
	return result;
	}

int trace_header(int learn) {
	time_t now;
	struct tm *local;
	time(&now);
	local = localtime(&now);
	char buffer[20];
	strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", local);
	if(TraceDetail && !AllItems) {
		Print(wTrace,"# Header\n");
		Print(wTrace,"# Seed: %ld\n",(long)Seed);
		if(Analyzing) {
			if(learn) Print(wTrace,"# Mode: Learn\n");
			else Print(wTrace,"# Mode: Analyze\n");
			}
		else if(Improvize) {
			Print(wTrace,"# Mode: Improvize\n");
			Print(wTrace,"# Items requested: %d\n",MaxItemsProduce);
			}
		Print(wTrace,"# Run date: %s\n",buffer);
		Print(wTrace,"[Grammar Snapshot]\n");
		DisplayGrammar(&Gram,wTrace,TRUE,TRUE,TRUE);
		Print(wTrace,"\n# Body\n[Trace]");
		}
	return OK;
	}