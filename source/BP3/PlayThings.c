// PlayThings.c (BP3) 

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


int PlaySelection(int w, int all) {
	char c;
	int i,ch,r,improvize,asked,askedvariables,derivevariables,check;
	tokenbyte **p_a;
	long origin,originmem,next_origin,firstorigin,end,x;

	if(Panic || (CheckEmergency() != OK)) return(ABORT);

	if(OutCsound) PrepareCsFile(); // The same file will be used for all chunks or items
	// if(WriteMIDIfile) PrepareMIDIFile(); 2024-07-12

	asked = FALSE;
	/* if(w != LastComputeWindow && w >= 0 && w < WMAX && Editable[w]) LastComputeWindow = w;
	w = LastComputeWindow; */  
	if(w < 0 || w >= WMAX || !Editable[w]) {
		BPPrintMessage(1,odError,"=> Err. PlaySelection(). Incorrect window index");
		return(MISSED);
		}

	// if(WillRandomize) ReseedOrShuffle(RANDOMIZE);

	TextGetSelection(&origin,&end,TEH[w]);
	if(all) {
		BPPrintMessage(1,odInfo,"👉 No detailed message when processing chunks or units.\n\n");
		PlayAllChunks = TRUE;
		}

	r = ABORT;

	if(!CompiledAl  || (!CompiledGr && (AddBolsInGrammar() > BolsInGrammar))) {
		CompiledAl = FALSE;
		if((r=CompileAlphabet()) != OK) goto END;
		}

	if((r=UpdateGlossary()) != OK) goto END; // 2026-12-06 Glossary ("-gl" file), see Glossary.c
	if(CompileRegressions() != OK) goto END;

	r = MISSED;
	if(ResetControllers) {
		for(ch=0; ch < MAXCHAN; ch++) {
			(*p_Oldvalue)[ch].volume = -1;
			(*p_Oldvalue)[ch].panoramic = -1;
			(*p_Oldvalue)[ch].pressure = -1;
			(*p_Oldvalue)[ch].pitchbend = -1;
			(*p_Oldvalue)[ch].modulation = -1;
			}
		ResetRememberedParameters(); // 2026-11-12 - fixed by Claude
	//	if(ResetControllers) ResetMIDIControllers(NO,NO,YES);
		}
	if(InitThere == 1) FirstTime = TRUE;
	if(p_InitScriptLine != NULL) { // 2026-12-05 All instructions of INIT:, also with a "Play" one (InitThere == 1) - by Claude
		r = ExecInitScript(INIT_SETTINGS);
		if(r != OK) goto END;
		}
	firstorigin = origin; p_a = NULL;
	askedvariables = derivevariables = FALSE;

	end = GetTextHandleLength(TEH[w]);

	if(JoinItemLines(w,origin) == ABORT) return(ABORT); // 2026-11-27
	end = origin;
	while(TRUE) {
		c = GetTextChar(w,end);
		if(c == '\0') break;
		end++;
		}

	LastChunk = FALSE;
//	while((originmem = origin) < end) {
	while(origin < end) {
		if((r=stop(0,"PlaySelection")) != OK) return ABORT;
		// 2026-11-08 Skip the remaining linefeed of CRLF, and empty lines - fixed by Claude
		while(origin < end && ((c = GetTextChar(w,origin)) == '\r' || c == '\n')) origin++;
		if(origin >= end) break;
		next_origin = origin;
		time(&ProductionStartTime);
		while(TRUE) {
			c = GetTextChar(w,next_origin);
			if(c == '\r' || c == '\n' || c == '\0') break;
			next_origin++;
			if(next_origin > end) {
				BPPrintMessage(0,odError,"=> Error searching for linefeed\n");
				SelectOn = FALSE; return(MISSED);
				}
			}
		if(OnlyCommentsInLine(w,origin,next_origin)) {
			// 2026-11-08 A line containing only [comments], such as a title above the item, is not a chunk to be played - fixed by Claude
			if((next_origin + 1) >= end) break;
			origin = next_origin + 1;
			continue;
			}
	//	BPPrintMessage(1,odInfo,"@ origin = %ld next_origin = %ld end = %ld\n",(long)origin,(long)next_origin,(long)end);
		if(next_origin < (origin + 1)) break;
		if((next_origin + 1) >= end) LastChunk = TRUE;
		r = OK;
		SetSelect(origin,next_origin,TEH[w]);
		if(!Improvize) BPPrintMessage(1,odInfo,"Playing chunk %d\n",(Chunk_number + 1));
		Nplay = 1;
		SaidTooComplex = ShownBufferSize = FALSE;
	//	BPPrintMessage(1,odInfo,"Selection %ld to %ld (up to %ld)\n",(long)origin,(long)next_origin,(long)end);
		if((r=SelectionToBuffer(FALSE,FALSE,w,&p_a,&origin,PROD)) != OK) {
			MyDisposeHandle((Handle*)&p_a);
			// Could already be NULL because of PolyExpand()
			if(ScriptExecOn) r = OK;
			if(stop(0,"PlaySelection") != OK) r = ABORT;
			goto END;
			}
		if(!NoVariable(&p_a)) {
		/*	if(!askedvariables) {
				askedvariables = TRUE;
				r = Answer("Selection contains variables. Use grammar to derive them",'Y');
				if(r == ABORT) {
					r = OK;
					MyDisposeHandle((Handle*)&p_a);
					goto END;
					}
				derivevariables = r;
				} */
			derivevariables = OK;
			if(!derivevariables) {
				r = OK;
				goto NOVARIABLE;
				}
			MyDisposeHandle((Handle*)&p_a);
		//	SetSelect(originmem,next_origin,TEH[w]);
		//	Sel1 = origin; Sel2 = firstorigin;
			if((r=CompileCheck()) != OK) goto END;
			// Selection could be changed while compiling if w = wGrammar, but this no longer happens
		//	origin = Sel1; firstorigin = Sel2;
		//	TextGetSelection(&originmem,&next_origin,TEH[w]);
			Ctrlinit();
			if(!AllowRandomize) ResetRandom();
		/*	else {
				asked = TRUE;
				if(UsedRandom && !ScriptExecOn && !AllItems && !AEventOn && !asked) {
					if((r=Answer("Reset random sequence",'N')) == OK) ResetRandom();
					UsedRandom = FALSE;
					asked = TRUE;
					}
				} */
			if((r = ProduceItems(w,FALSE,FALSE,NULL)) != OK) goto END;
			}
		else {
			NOVARIABLE:
					if(r == OK) {
					//	BPPrintMessage(1,odInfo,"@@@ PlayBuffer\n");
						r = PlayBuffer(&p_a,NO);	// HERE WE DO IT
						if(r != OK) goto END;
						CarryRememberedParameters();	// 2026-11-12 The values of this chunk apply to the next ones - fixed by Claude
						}
				//	MyDisposeHandle((Handle*)&p_a);
					// Could already be NULL because of PolyExpand()
					if(r == ABORT || r == EXIT) {
						if(Panic) return ABORT;
						break;
						}
			}
		if(LastChunk) break;
		origin = next_origin + 1;
		}

	END:
	if(r == OK) SetSelect(firstorigin,end,TEH[w]);

	ResetMIDIfile();
	return(r);
	}


static int ItemLineType(const char *t,long n) {
	// Type of a line of text 't' of length 'n', spaces at both ends removed: 0 empty, 1 item, 2 file name (e.g. "-se.kathak"), 3 comment line ("//"), 4 start of a chunk made by data.php ("[chunk 2] ...")
	if(n == 0) return(0);
	if(n >= 4 && t[0] == '-' && isalpha((unsigned char)t[1]) && isalpha((unsigned char)t[2]) && t[3] == '.') return(2);
	if(n >= 2 && t[0] == '/' && t[1] == '/') return(3);
	if(n >= 7 && strncmp(t,"[chunk ",7) == 0) return(4);
	return(1);
	}

int JoinItemLines(int w,long start) {
	// 2026-11-27 Each line of the text is played as a chunk, so an item written on several lines was played as several chunks, and its graphics showed only the first one (item #1 of -da.kathak, whose phrase is wrapped on 5 lines), and an expression continued on the next line was incorrect (item #2: "'{' and '}' are not balanced").
	// The lines of an item are now joined with spaces into a single line. Lines are not joined across an empty line (end of an item), a file name ("-se.NAME"), a comment line ("//"), or the start of a chunk made by the "PLAY safe" of data.php ("[chunk N]").
	// A line whose braces are balanced and which contains a comma or a period outside braces is a polymetric expression without its braces ("C4 D4, E4 F4 G4", "a b . c d e"): it is put between braces, otherwise it would take the next lines into its last field, or its beats would be shared with them. Text between [ ] or ( ) is ignored. - by Claude
	char **h,*text,*out,c;
	long len,i,j,k,ls,le,ts,te,ko,linestart;
	int type,level,comma,inrun,nlogical,first;

	if(w < 0 || w >= WMAX || TEH[w] == NULL) return(MISSED);
	h = WindowTextHandle(TEH[w]);
	len = GetTextHandleLength(TEH[w]);
	if(h == NULL || start < 0 || start >= len) return(MISSED);
	text = *h;
	if((out = (char*) malloc((size_t)(2 * len + 16))) == NULL) return(ABORT);
	memcpy(out,text,(size_t)start);
	ko = start;
	inrun = FALSE; nlogical = 0; level = 0; comma = FALSE; first = TRUE;
	linestart = ko;
	i = start;
	while(i <= len) {
		// Find the line from 'ls' to 'le' (excluded), and the start of the next one 'j'
		ls = i;
		le = ls;
		while(le < len && text[le] != '\r' && text[le] != '\n') le++;
		j = le;
		if(j < len && text[j] == '\r') j++;
		if(j < len && text[j] == '\n' && (j == le || text[j-1] == '\r')) j++;
		if(j == le && le < len) j++;
		ts = ls; te = le;
		while(ts < te && (text[ts] == ' ' || text[ts] == '\t')) ts++;
		while(te > ts && (text[te-1] == ' ' || text[te-1] == '\t')) te--;
		type = ItemLineType(text + ts,te - ts);
		if(inrun && type != 1) {
			// End of a run of item lines
			if(!first && nlogical > 1 && comma && level == 0) { // Last logical line of the run needs braces
				memmove(out + linestart + 1,out + linestart,(size_t)(ko - linestart));
				out[linestart] = '{'; ko++;
				out[ko++] = '}';
				}
			out[ko++] = '\n';
			inrun = FALSE;
			}
		if(type == 1 || type == 4) {
			if(!inrun) {
				inrun = TRUE; nlogical = 0; level = 0; comma = FALSE; first = TRUE;
				}
			if(level == 0) {
				// A new logical line starts here. The previous one, if it had a comma outside braces, is put between braces, as soon as the run has several logical lines.
				if(!first && comma) {
					memmove(out + linestart + 1,out + linestart,(size_t)(ko - linestart));
					out[linestart] = '{'; ko++;
					out[ko++] = '}';
					}
				if(!first) out[ko++] = ' ';
				linestart = ko;
				comma = FALSE;
				nlogical++;
				}
			else out[ko++] = ' ';
			for(k = ts; k < te; k++) {
				c = text[k];
				out[ko++] = c;
				if(c == '[') {
					while(k + 1 < te && text[k+1] != ']') out[ko++] = text[++k];
					continue;
					}
				if(c == '(') { // Arguments of a performance control, e.g. _tempo(1.5)
					while(k + 1 < te && text[k+1] != ')') out[ko++] = text[++k];
					continue;
					}
				if(c == '{') level++;
				else if(c == '}' && level > 0) level--;
				else if((c == ',' || c == '.') && level == 0) comma = TRUE; // Field or beat separator outside braces
				}
			first = FALSE;
			}
		else {
			// Empty line, file name or comment line: copied unchanged
			memcpy(out + ko,text + ls,(size_t)(le - ls));
			ko += le - ls;
			if(le < len || j > le) out[ko++] = '\n';
			}
		if(le >= len) break;
		i = j;
		if(i >= len) break;
		}
	if(inrun) {
		if(!first && nlogical > 1 && comma && level == 0) {
			memmove(out + linestart + 1,out + linestart,(size_t)(ko - linestart));
			out[linestart] = '{'; ko++;
			out[ko++] = '}';
			}
		out[ko++] = '\n';
		}
	out[ko] = '\0';
	i = CopyStringToTextHandle(TEH[w],out);
	free(out);
	return(i);
	}


int OnlyCommentsInLine(int w,long start,long finish) {
	// Returns TRUE if text from 'start' to 'finish' (excluded) contains only spaces and [...] comments
	char c;
	long i;
	for(i = start; i < finish; i++) {
		c = GetTextChar(w,i);
		if(c == ' ' || c == '\t') continue;
		if(c != '[') return(FALSE);
		while(i < finish && GetTextChar(w,i) != ']') i++;
		if(i >= finish) return(FALSE); // Unclosed bracket: let the encoder report it
		}
	return(TRUE);
	}


int PlayBuffer(tokenbyte ***pp_buff,int onlypianoroll) {
	int r;
	if(Panic || CheckEmergency() != OK) return(ABORT);
	if((r=stop(1,"PlayBuffer")) != OK) return(r);
	if(Jbol < 3) NoAlphabet = TRUE;
	else NoAlphabet = FALSE;

	// BPPrintMessage(0,odInfo,"Running PlayBuffer()\n");
	if(FirstTime && !onlypianoroll) {
		if(p_Initbuff == NULL) {
		//	BPPrintMessage(0,odError,"=> Err. PlayBuffer(). p_Initbuff = NULL. ");
			BPPrintMessage(0,odError,"=> Err. PlayBuffer(). p_Initbuff = NULL\n");
			return(ABORT);
			}
		if((r = PlayBuffer1(&p_Initbuff,NO)) != OK) {
			BPPrintMessage(0,odError,"=> PlayBuffer1() cancelled\n");
			return(r);
			}
		WaitABit(1000L);	// This is necessary notably if sending a program change
		FirstTime = FALSE;
		}
	r = PlayBuffer1(pp_buff,onlypianoroll);
	// BPPrintMessage(1,odInfo,"r = %d\n",r);

	if(!PlaySelectionOn && ItemNumber > INT_MAX) ItemNumber = 1L;
	return(r);
	}


int PlayBuffer1(tokenbyte ***pp_buff,int onlypianoroll) {
	int result,i,j,nmax,dummy,finish,repeat,displayProducemem,
		showmessagesmem,usebufferlimitmem,again,store,a,b;
	UInt64 time_end_compute;
	long tmin,tmax,length,kmax;
	unsigned long maxseq;
	double maxseqapprox;
	unsigned long **p_imaxseq;
	tokenbyte **p_b;

	length = LengthOf(pp_buff);
	if(length < 1) return(OK); 
	finish = FALSE; dummy = 0;
	CurrentChannel = 1;

	// if(!NoVariable(pp_buff) && UpdateGlossary() != OK) return(ABORT);

	// We need to store the item in its current format to be able to derive it further
	p_b = NULL;
	store = FALSE;
	if(!Improvize && !PlaySelectionOn && !onlypianoroll) store = TRUE;
	if(store) {
		if((p_b=(tokenbyte**) GiveSpace((Size) MyGetHandleSize((Handle)*pp_buff))) == NULL)
			return(ABORT);
		if(CopyBuf(pp_buff,&p_b) == ABORT) return(ABORT);
		}

	// 2026-12-06 Variables defined in the glossary are replaced by their definitions (see Glossary.c) - by Claude
	if(GlossGram.p_subgram != NULL && (result=ApplyGlossary(pp_buff)) != OK) goto SORTIR;
	// 2026-12-20 Tala of the item, for the prosody of spoken objects (Prosody.c) - by Claude
	ProsodyItemTala(*pp_buff);

	/*	BP2 version
	//// Using glossary
	if(GlossGram.p_subgram != NULL && NeedGlossary(pp_buff) && !onlypianoroll) {
		displayProducemem = DisplayProduce;
		showmessagesmem = ShowMessages;
		usebufferlimitmem = UseBufferLimit;
		MaxDeriv = MAXDERIV;
		if((result=MakeComputeSpace(MaxDeriv)) != OK) goto SORTIR;
		DisplayProduce = ShowMessages = UseBufferLimit = finish = repeat = FALSE;
		if(MaxConsoleTime > 0L)
			time_end_compute = getClockTime() + ((UInt64) MaxConsoleTime * 1000000);
		else time_end_compute = 0L;
		
		//////  Make derivation (unique substitution) with glossary ///////
		result = ComputeInGram(pp_buff,&GlossGram,1,0,&length,&finish,&repeat,PROD,FALSE,
			&dummy,&dummy,time_end_compute);
		/////
		DisplayProduce = displayProducemem;
		ShowMessages = showmessagesmem;
		UseBufferLimit = usebufferlimitmem;
		if(result != OK) goto SORTIR;
		} */

	result = OK;
 	ShowMessages = TRUE; // 2024-05-23
	int trace_play = 0;
	if(trace_play) {
		i = 0;
		BPPrintMessage(1,odInfo,"\nPlayBuffer1 before PolyMake:\n");
		while(TRUE) {
			a = (**pp_buff)[i]; b = (**pp_buff)[i+1];
			if(a == TEND && b == TEND) break;
			BPPrintMessage(1,odInfo,"%d %d, ",a,b);
			i += 2;
			}
		BPPrintMessage(0,odInfo,"\n");
		}
	PolyTempoTags = TRUE; // 2026-11-26 Tags of _tempo() for TimeBaseSetStructure()
	while((result=PolyMake(pp_buff,&maxseqapprox,YES)) == AGAIN){};
	PolyTempoTags = FALSE;
	TimeBaseSetStructure(result == OK ? *pp_buff : NULL); // 2026-11-25 Tempo map of the item for the ticks of a time base (see TimeBase.c)
	TimeBaseRemoveTags(*pp_buff);
	if(trace_play) {
		i = 0;
		BPPrintMessage(1,odInfo,"\nPlayBuffer after PolyMake:\n");
		while(TRUE) {
			a = (**pp_buff)[i]; b = (**pp_buff)[i+1];
			if(a == TEND && b == TEND) break;
			BPPrintMessage(1,odInfo,"%d %d, ",a,b);
			i += 2;
			}
		BPPrintMessage(0,odInfo,"\n");
		}
	if(result == EMPTY) {
		result = OK; goto SORTIR;
		}
	if(result != OK) goto SORTIR;

	if((result=MakeEventSpace(&p_imaxseq)) != OK) goto SORTIR;

	again = FALSE;
		
	SETTIME:
	if((result=CheckLoadedPrototypes()) != OK) {
		BPPrintMessage(1,odInfo, "=> No sound-object prototypes loaded\n");
		goto RELEASE;
		}
	SetTimeOn = TRUE; nmax = 0;
	if((result = TimeSet(pp_buff,&kmax,&tmin,&tmax,&maxseq,&nmax,p_imaxseq,maxseqapprox)) == MISSED || result == ABORT || result == EXIT) {
		SetTimeOn = FALSE;
		if(result == MISSED) ShowError(37,0,0);
		if(Panic) return ABORT;
		if(result == ABORT || result == EXIT) goto RELEASE; 
		result = MISSED;
		goto RELEASE;
		}
	if(result == AGAIN) again = TRUE;
	result = OK;
	SetTimeOn = FALSE;
	if(trace_play) BPPrintMessage(1,odInfo,"\n@ tmin = %ld, tmax = %ld, rtMIDI = %d\n",(long)tmin,(long)tmax,rtMIDI);
	TimeBaseSetItemEnd(tmax,maxseq); // 2026-11-25 Vertical lines of the ticks of a time base in the graphics; 2026-11-26 dates of the phase diagram (see TimeBase.c)

	// 2026-12-28 A note missing from its scale was played with the pitch of another one - fixed by Claude
	if((result=CheckNotesInScales(kmax)) != OK) {
		if(Improvize) result = ABORT; // An item not played isn't counted: the improvisation would never end
		goto RELEASE;
		}

	// if(ShowGraphic) BPPrintMessage(0,odInfo, "Shall we draw graphics?\n");
	if(Create_set) {
		if(ErrorDuration > 0) return(MISSED);
		if(trace_play) BPPrintMessage(1,odInfo,"Calling MakeSound() [4]\n");
		result = MakeSound(&kmax,maxseq,nmax+1,tmin,tmax,NULL);
		}
	else {
		if(onlypianoroll || (ShowGraphic && p_Initbuff != (*pp_buff) && POLYconvert && (tmax > tmin || Nature_of_time == SMOOTH))) {
			if(!ShowPianoRoll && !onlypianoroll && !EventListOn) {
				result = DrawItem(wGraphic,p_Instance,NULL,NULL,kmax,tmin,tmax,maxseq,0,nmax,p_imaxseq,TRUE,TRUE,NULL);
				if(OutCsound || WriteMIDIfile || rtMIDI || OutBPdata) {
					if(trace_play)
						BPPrintMessage(1,odInfo,"Calling MakeSound() [1]\n");
					result = MakeSound(&kmax,maxseq,nmax+1,tmin,tmax,NULL);
					}
				}
			else {
				if(trace_play)
					BPPrintMessage(1,odInfo,"Calling MakeSound() [2]\n");
		/*		PianorollShift = MIDIsetUpTime;
				Tcurr = LastTime / Time_res; */
				if(rtMIDI && !onlypianoroll && !Improvize && !PlayAllChunks) {
					// 2026-11-11 In real time, draw the object graph before playing, so that it is complete if the performance is stopped.
					// Not with improvize or chunks, because the time shift of their object graphs is set when drawing the pianoroll - fixed by Claude
					result = DrawItem(wGraphic,p_Instance,NULL,NULL,kmax,tmin,tmax,maxseq,0,nmax,p_imaxseq,TRUE,TRUE,NULL);
					if(result == OK) result = MakeSound(&kmax,maxseq,nmax+1,tmin,tmax,NULL);
					}
				else {
					result = MakeSound(&kmax,maxseq,nmax+1,tmin,tmax,NULL);
					if(result == OK) result = DrawItem(wGraphic,p_Instance,NULL,NULL,kmax,tmin,tmax,maxseq,0,nmax,p_imaxseq,TRUE,TRUE,NULL);
					}
				}
			}
		else if(OutCsound || WriteMIDIfile || EventListOn || rtMIDI || OutBPdata) {
			if(trace_play) 
				BPPrintMessage(1,odInfo,"Calling MakeSound() [3]\n");
			result = MakeSound(&kmax,maxseq,nmax+1,tmin,tmax,NULL);
			if(result == OK) 
				result = DrawItem(wGraphic,p_Instance,NULL,NULL,kmax,tmin,tmax,maxseq,0,nmax,p_imaxseq,TRUE,TRUE,NULL);
			}
		}
	

	/*if(result == AGAIN) {    // NOT USED AT THE MOMENT
		again = TRUE;
		result = OK;
		}
	if((onlypianoroll || ShowPianoRoll) && !OutCsound) goto RELEASE;

	PLAYIT:
	if(result == OK) result = MakeSound(&kmax,maxseq,nmax+1,tmin,tmax,NULL);
	if(result == AGAIN) again = TRUE;
	if(again || EventState == AGAIN) {
		again = FALSE; result = OK;
		goto PLAYIT;
		} */

	RELEASE:
	// BPPrintMessage(0,odError,"@@ End MakeSound() nmax = %ld\n",(long)nmax);
	if(result == ABORT || result == EXIT) return(result);
	if(ReleasePhaseDiagram(nmax,&p_imaxseq) != OK) return(ABORT);
	if(result == MISSED) BPPrintMessage(0,odInfo,"Item ignored\n");

	SORTIR:
	if(store) {
		// Restore original item
		if(CopyBuf(&p_b,pp_buff) == ABORT) return(ABORT);
		MyDisposeHandle((Handle*)&p_b);
		}
	// BPPrintMessage(0,odInfo,"@@ End PlayBuffer1()\n");
	return(result);
	}


int PlayHandle(char** p_line,int onlypianoroll) {
	tokenbyte **p_ti;
	char c,*p1,*p2;
	int i,i0,im,ch,r,improvize,meta=0,asked,askedvariables,derivevariables;
	p_context *p_plx,*p_prx,plx,prx;
	long x,tr;

	if(p_line == NULL) {
		BPPrintMessage(0,odError,"=> Err. PlayHandle(). p_line == NULL");
		return(OK);
		}
	if((*p_line)[0] == '\0') return(OK);

	if(!rtMIDI && !OutCsound && !onlypianoroll) {
		BPPrintMessage(0,odError,"Both MIDI and Csound outputs are inactive. Item can't be played");
		BPActivateWindow(SLOW,wSettingsBottom);
		return(MISSED);
		}

	r = MISSED;
	asked = FALSE;

	if(!CompiledAl || (!CompiledGr && (AddBolsInGrammar() > BolsInGrammar))) {
		CompiledAl = FALSE;
		if((r=CompileAlphabet()) != OK) return(r);
		}
	if(!onlypianoroll) {
		if(CompileRegressions() != OK) return(r);
		if(ResetControllers) {
			for(ch=0; ch < MAXCHAN; ch++) {
				(*p_Oldvalue)[ch].volume = -1;
				(*p_Oldvalue)[ch].panoramic = -1;
				(*p_Oldvalue)[ch].pressure = -1;
				(*p_Oldvalue)[ch].pitchbend = -1;
				(*p_Oldvalue)[ch].modulation = -1;
				}
			ResetRememberedParameters(); // 2026-11-12 - fixed by Claude
			// if(ResetControllers) ResetMIDIControllers(NO,NO,YES);
			}
		}

	// if(WillRandomize) ReseedOrShuffle(RANDOMIZE);
	
	r = MISSED; p_ti = NULL;
	i = 0; im = MyHandleLen(p_line);
	askedvariables = derivevariables = FALSE;

	while(TRUE) {
		SaidTooComplex = ShownBufferSize = FALSE;
		if((r=stop(0,"PlayHandle")) != OK) return ABORT;
		while(i < im && (isspace(c=(*p_line)[i]) || c == '\0')) i++;
		i0 = i;
		if(i >= im) break;
ENCODE:
		if(c == '/' && i < (im-1) && (*p_line)[i+1] == '/') {	// Skip C-like remarks
			while(i < im && (*p_line)[i] != '\r' && (*p_line)[i] != '\n' && (*p_line)[i] != '\0')
				i++;
			continue;
			}
		p1 = &((*p_line)[i]);
		while(i < im && (*p_line)[i] != '\r' && (*p_line)[i] != '\n' && (*p_line)[i] != '\0')
			i++;
		p2 = &((*p_line)[i-1]);
		i++;
		p_plx = &plx; p_prx = &prx;
		*p_plx = *p_prx = NULL;
	//	BPPrintMessage(1,odInfo,"@@@ Encode\n");
		p_ti = Encode(&Gram,FALSE,TRUE,0,0,&p1,&p2,p_plx,p_prx,&meta,0,NULL,FALSE,&r);
		if(p_ti == NULL) {
			if(r != OK) {
				MyDisposeHandle((Handle*)&p_ti);
				Panic = TRUE;
				return(r);
				}
			continue;
			}
		else {
			if(TRUE || NoVariable(&p_ti)) { // 2026-03-20
NOVARIABLE:
		//		BPPrintMessage(1,odInfo,"@@@ onlypianoroll = %d\n",onlypianoroll);
				r = PlayBuffer(&p_ti,onlypianoroll);
				}
			else {
				if(!askedvariables) {
					r = Answer("Selection contains variables. Use grammar to derive them",'Y');
					askedvariables = TRUE;
					if(r == ABORT) {
						r = OK;
						MyDisposeHandle((Handle*)&p_ti);
						break;
						}
					derivevariables = r;
					}
				if(!derivevariables) goto NOVARIABLE;
				if(!CompiledGr) {
					MyDisposeHandle((Handle*)&p_ti);
				//	if(PlaySelectionOn > 0) PlaySelectionOn--; // Fixed by BB 2021-02-17
					if((r=CompileCheck()) != OK) break;
					i = i0;
					goto ENCODE;
					}
				if(!AllowRandomize) ResetRandom();
				else {
					if(UsedRandom && !ScriptExecOn && !AllItems && !AEventOn && !asked) {
						if((r=Answer("Reset random sequence",'N')) == OK) ResetRandom();
						UsedRandom = FALSE;
						asked = TRUE;
						}
					}
				r = ProduceItems(0,FALSE,FALSE,&p_ti);
				}
		//	if(PlaySelectionOn > 0) PlaySelectionOn--; // Fixed by BB 2021-02-17
		
			if(!onlypianoroll) ResetMIDIfile();
			}
		MyDisposeHandle((Handle*)&p_ti);
		if(r == ABORT || r == EXIT) break;
		}
	return(r);
	}


int TextToMIDIstream(int w) {
	int i,r,improvize,t,showmessages;
	MIDIcode **ptr1;
	tokenbyte **p_a;
	long origin,end,tr,x;

	if(CheckEmergency() != OK) return(ABORT);

	if(w < 0 || w >= WMAX || !Editable[w]) {
		if(Beta)
			BPPrintMessage(0,odError,"=> Err. TextToMIDIstream(). Incorrect window index");
		return(MISSED);
		}
	if(!StrikeAgainSettings) {
		r = BPPrintMessage(0,odError,"The strike mode setting is \"Don't strike again NoteOn's\", which is unusual.");
		}
	TextGetSelection(&origin, &end, TEH[w]);
	if(end <= origin) {
		BPPrintMessage(0,odError,"Selection is empty");
		BPActivateWindow(SLOW,w);
		return(MISSED);
		}
	showmessages = ShowMessages;
	ShowMessages = FALSE;
	
	// PlaySelectionOn++; // Fixed by BB 2021-02-17
	// ResetMIDI(TRUE);

	r = ABORT; p_a = NULL;
	if(!CompiledAl  || (!CompiledGr && (AddBolsInGrammar() > BolsInGrammar))) {
		CompiledAl = FALSE;
		if((r=CompileAlphabet()) != OK) goto END;
		}
	r = MISSED;
	// FIXME ? Why is this done a second time? - akozar 20130830
	if(!CompiledAl  || (!CompiledGr && (AddBolsInGrammar() > BolsInGrammar))) {
		CompiledAl = FALSE;
		if((r=CompileAlphabet()) != OK) goto END;
		}
	r = OK;
	SetSelect(origin,end,TEH[w]);
	ShowMessage(TRUE,wMessage,"Converting selected text to sound-object prototype...");
	Nplay = 1;
	if((r=SelectionToBuffer(FALSE,FALSE,w,&p_a,&origin,PROD)) != OK) {
		MyDisposeHandle((Handle*)&p_a);
		if(ScriptExecOn) r = OK;
		goto END;
		}
	if(!NoVariable(&p_a)) {
		BPPrintMessage(0,odError,"You can't convert the selection because it contains text that BP3 interprets as variables");
		MyDisposeHandle((Handle*)&p_a);
		goto END;
		}
	else {
		PleaseWait();
		if(Stream.code == NULL) {
			if((ptr1 = (MIDIcode**) GiveSpace((Size) 200L * sizeof(MIDIcode))) == NULL) {
				r = ABORT; goto END;
				}
			Stream.code = ptr1;
			}
		ItemCapture = TRUE;
		Stream.i = Stream.imax = ZERO;
		Stream.period = ZERO;
		Stream.cyclic = FALSE;
		if(r == OK) r = PlayBuffer(&p_a,NO);
		MyDisposeHandle((Handle*)&p_a);
		if(Stream.i <= ZERO) BPPrintMessage(0,odError,"No events were captured...");
		else Stream.imax = Stream.i;
		Stream.pclock = (long) Pclock;
		Stream.qclock = (long) Qclock;
		ItemCapture = FALSE;
		}
	// if(ResetControllers) ResetMIDIControllers(NO,YES,YES);

	END:
	if(PlaySelectionOn) {
		PlaySelectionOn = FALSE; // Fixed by BB 2021-02-17
		BPPrintMessage(0,odInfo,"End of playing selection\n");
		}
	ShowMessages = showmessages;
	
	// HideWindow(Window[wMessage]);
	return(r);
	}


int PasteStreamToPrototype(int j, int what) {
	long maxsize,newsize,i,ifrom,ito,k,p,offset;
	Size n;
	MIDIcode **ptr1;
	int longerCsound;
	Milliseconds gap,tfrom,tto,datestream,dateproto;
	double alpha;

	if(j < 2 || j >= Jbol) return(MISSED);
	if(Stream.imax <= ZERO) return(OK);

	if((*pp_MIDIcode)[j] == NULL) {
		if((ptr1 = (MIDIcode**) GiveSpace((Size) 50L * sizeof(MIDIcode))) == NULL) return(ABORT);
		(*pp_MIDIcode)[j] = ptr1;
		}
	maxsize = (long) MyGetHandleSize((Handle)(*pp_MIDIcode)[j]);
	maxsize = (maxsize / sizeof(MIDIcode));

	if(DurationToPoint(pp_MIDIcode,NULL,p_MIDIsize,j) != OK) return(ABORT);

	ifrom = ito = -1L;;
	tfrom = ZERO;
	if((*p_Tpict)[j] != Infneg) {
		if((*p_Tpict)[j] >= ZERO) tfrom = (*p_Tpict)[j];
		else tfrom = ZERO;
		tto = tfrom + (*Stream.code)[Stream.imax - 1L].time;
		for(i=ZERO; i < (*p_MIDIsize)[j]; i++) {
			if(ifrom == -1L && (*((*pp_MIDIcode)[j]))[i].time >= tfrom) {
				ifrom = FindGoodInsertPoint(j,i);
				}
			if((*((*pp_MIDIcode)[j]))[i].time >= tto) {
				ito = FindGoodInsertPoint(j,i);
				break;
				}
			}
		if(ifrom == -1L) ifrom = ito = (*p_MIDIsize)[j];
		else if(ito == -1L) ito = (*p_MIDIsize)[j];
		}
	StopWait();

	(*p_Ifrom)[j] = ifrom;
	if(ifrom < ZERO || ito < ZERO) {
		BPPrintMessage(0,odError,"=> Err. in PasteStreamToPrototype(). ifrom < ZERO || ito < ZERO");
		ifrom = ZERO;
		}

	// Resize handles if necessary
	while((newsize+1L) >= maxsize) {	// +1L for the case Stream.period > 0
		ptr1 = (*pp_MIDIcode)[j];
		if((ptr1 = (MIDIcode**)IncreaseSpace((Handle)ptr1)) == NULL) goto ERR;
		(*pp_MIDIcode)[j] = ptr1;
		maxsize = (long) MyGetHandleSize((Handle)(*pp_MIDIcode)[j]);
		maxsize = (maxsize / sizeof(MIDIcode));
		}
		
	// Calculate dilation ratio
	if(Stream.pclock > ZERO) {
		if((*p_Tref)[j] > EPSILON) {
			alpha = (((double)Stream.pclock * 1000.) / Stream.qclock) / (*p_Tref)[j];
			}
		else {
			alpha = 1.;
			(*p_Tref)[j] = ((double)Stream.pclock * 1000.) / Stream.qclock;
			}
		}
	else alpha = 1.;

	(*p_Dur)[j] = ((*((*pp_MIDIcode)[j]))[newsize-1].time);
	// This value will be corrected by SetPrototypeDuration()

	(*p_MIDIsize)[j] = newsize;

	if(PointToDuration(pp_MIDIcode,NULL,p_MIDIsize,j) != OK) return(ABORT);
		
	(*p_Quan)[j] = 0.;
	SetPrototypeDuration(j,&longerCsound);

	SORTIR:
	return(OK);

	ERR:
	PointToDuration(pp_MIDIcode,NULL,p_MIDIsize,j);
	return(ABORT);
	}


int UndoPasteSelection(int j) {
	long i;
	int longerCsound;

	for(i=((*p_Ifrom)[j]+Stream.imax); i < (*p_MIDIsize)[j]; i++) {
		(*((*pp_MIDIcode)[j]))[i-Stream.imax] = (*((*pp_MIDIcode)[j]))[i];
		}
	(*p_MIDIsize)[j] -= Stream.imax;
	SetPrototypeDuration(j,&longerCsound);
	return(OK);
	}


int ChangedProtoType(int j) {
	(*p_PasteDone)[j] = FALSE;
	return(OK);
	}


long FindGoodInsertPoint(int j,long i) {
	long k,oldk;
	int c,status;
	Milliseconds date;

	if(j < 2 || j >= Jbol) return(i);
	date = (*((*pp_MIDIcode)[j]))[i].time;	// We're in "point" representation
	for(k=oldk=i; k < (*p_MIDIsize)[j]; k++) {
		c = (*((*pp_MIDIcode)[j]))[k].byte;
		if((*((*pp_MIDIcode)[j]))[k].time != date) {
			k = oldk;
			break;
			}
		status = c - (c % 16);
		if(status == NoteOff || (status == NoteOn && (*((*pp_MIDIcode)[j]))[k+2].byte == 0)) {
			oldk = k;
			k += 2;
			continue;
			}
		break;
		}
	return(k);
	}


int CaptureCodes(int j) {
	long i,maxcodes;

	if(Answer("Capture the MIDI stream of this sound-object prototype to paste it later to another prototype",'Y')
		!= OK) return(OK);
	if(Stream.imax > ZERO) {
		if(Answer("This will delete currently captured codes. Proceed anyway",'N') != OK) return(OK);
		}
	PleaseWait();
	maxcodes = (*p_MIDIsize)[j];
	if(Stream.code == NULL) {
		if((Stream.code = (MIDIcode**) GiveSpace((Size)maxcodes * sizeof(MIDIcode))) == NULL)
			return(ABORT);
		}
	else {
		MySetHandleSize((Handle*)&(Stream.code),(Size)maxcodes * sizeof(MIDIcode));
		}
	Stream.imax = maxcodes;
	Stream.pclock = (*p_Tref)[j];
	Stream.qclock = 1000L;
	Stream.period = ZERO;
	Stream.cyclic = FALSE;

	if(DurationToPoint(pp_MIDIcode,NULL,p_MIDIsize,j) != OK) return(ABORT);

	for(i=0; i < maxcodes; i++) {
		(*Stream.code)[i] = (*((*pp_MIDIcode)[j]))[i];
		}
	if(PointToDuration(pp_MIDIcode,NULL,p_MIDIsize,j) != OK) return(ABORT);
	return(OK);
	}


int ExpandSelection(int w) {
	int r,wout,finish,ifunc,dirtymem,hastabs;
	tokenbyte **p_a;
	long origin,end,neworigin,newend,dummy,length;
	double maxseq;
	
	if(CheckEmergency() != OK) return(ABORT);
	if(!CompiledAl  || (!CompiledGr && (AddBolsInGrammar() > BolsInGrammar))) {
		CompiledAl = FALSE;
		if((r=CompileAlphabet()) != OK) return(r);
		}
	p_a = NULL;
	wout = OutputWindow;
	ExpandOn = OkShowExpand = TRUE;
	
	origin = 0L;
	end = GetTextHandleLength(TEH[w]);

	SetSelect(origin,end,TEH[w]);
	
	if((r = SelectionToBuffer(FALSE,FALSE,w,&p_a,&origin,PROD)) != OK) {
		MyDisposeHandle((Handle*)&p_a);
		// Could be NULL because of PolyExpand()
		goto SORTIR;
		}

	while((r=PolyMake(&p_a,&maxseq,NO)) == AGAIN);
	
	if(r == ABORT || r == EXIT) goto SORTIR;
	if(r == OK) {
	//	SetSelect(newend,newend,TEH[wout]);
	//	if(newitem) Print(wout,"\n");
	//	else TextGetSelection(&dummy, &neworigin, TEH[wout]);
		Print(wout,"\n");
		my_sprintf(Message,"Ratio = %lu, Prod = %lu, Kpress = %lu\n\n",(unsigned long)Ratio,(unsigned long)Prod,(unsigned long)Kpress);
		Print(wout,Message);
		if(Prod == Ratio) r = PrintArg(FALSE,FALSE,TRUE,FALSE,FALSE,FALSE,stdout,wout,pp_Scrap,&p_a);
		else {
			my_sprintf(Message,"[Rescaled, dilation ratio = %.0f] ",(Prod/Ratio));
			Print(wout,Message);
			Print(wout,"\n");
			r = PrintArg(FALSE,FALSE,TRUE,FALSE,FALSE,FALSE,stdout,wout,pp_Scrap,&p_a);
			}
		if(OkShowExpand) {
			Print(wout,"\n");
			r = PrintArg(DisplayMode(&p_a,&ifunc,&hastabs),FALSE,FALSE,TRUE,FALSE,FALSE,stdout,wout,pp_Scrap,&p_a);
			}
		else Print(wout,"\nThis expression is too complex for being displayed comprehensively!\n");
		TextGetSelection(&dummy, &newend, TEH[wout]);
		BPActivateWindow(SLOW,wout);
		}
	MyDisposeHandle((Handle*)&p_a);
	// Could be NULL because of PolyExpand()
/*	if(r == EXIT || r == STOP || r == ABORT) goto SORTIR;
	newitem = TRUE;
	}
	SetSelect(neworigin,newend,TEH[wout]);
	ShowSelect(CENTRE,wout); */
	
	SORTIR:
	ExpandOn = FALSE;
	return(r);
	}


int ShowPeriods(int w) {
	// Not used any more
	int r,finish,ifunc,hastabs;
	tokenbyte **p_a;
	long origin,end,oldorigin,neworigin,oldend,newend,dummy,length;
	double maxseq;

	if(CheckEmergency() != OK) return(ABORT);
	if(w < 0 || w >= WMAX) {
		BPPrintMessage(0,odError,"=> Err. ShowPeriods(). Incorrect window index");
		return(MISSED);
		}
	if(w != LastEditWindow && Editable[w]) LastEditWindow = w;
	w = LastEditWindow;
	TextGetSelection(&origin, &end, TEH[w]);
	if(origin >= end) return(MISSED);
	if(!CompiledAl  || (!CompiledGr && (AddBolsInGrammar() > BolsInGrammar))) {
		CompiledAl = FALSE;
		if((r=CompileAlphabet()) != OK) return(r);
		}
	newend = end;
	p_a = NULL;
	while(origin < end) {
		SetSelect(origin,end,TEH[w]);
		oldorigin = origin;
		if((r = SelectionToBuffer(FALSE,FALSE,w,&p_a,&origin,PROD)) != OK) {
			MyDisposeHandle((Handle*)&p_a);
			// Could be NULL because of PolyExpand()
			return(r);
			}
		if(LengthOf(&p_a) > 0) {
			oldend = origin - 1;
			while(isspace(GetTextChar(w,oldend))) oldend--;
			oldend++;
			SetSelect(oldorigin,oldend,TEH[w]);
			LastAction = SPACESELECTION;
			UndoWindow = w;
			TextGetSelection(&UndoPos, &dummy, TEH[w]);
			TextDelete(w);
			while((r=PolyMake(&p_a,&maxseq,NO)) == AGAIN);
			if(r == ABORT || r == EXIT) goto BAD;
			int datamode = DisplayMode(&p_a,&ifunc,&hastabs);
			r = PrintArg(datamode,FALSE,FALSE,TRUE,FALSE,FALSE,stdout,w,pp_Scrap,&p_a);
			if(r != OK) goto BAD;
			TextGetSelection(&dummy, &newend, TEH[w]);
			end += newend - oldend;
			origin += newend - oldend;
			}
		MyDisposeHandle((Handle*)&p_a);
		// Could be NULL because of PolyExpand()
		}
	ShowSelect(CENTRE,w);
	return(r);

BAD:
	MyDisposeHandle((Handle*)&p_a);
	return(r);
	}

long LengthOf(tokenbyte ***pp_X) {          
	if(pp_X == NULL || *pp_X == NULL) {
		BPPrintMessage(0,odError,"=> Err 1 LengthOf()\n");
		Panic = TRUE;
		return ZERO;
		}                        
	if(**pp_X == NULL) {
		BPPrintMessage(0,odError,"=> Err 2 LengthOf()\n");
		Panic = TRUE;
		return ZERO;
		}
	Size sz = MyGetHandleSize((Handle)*pp_X);                     
	if(sz < 2 * sizeof(tokenbyte)) {
		BPPrintMessage(0,odError,"=> Err 3 LengthOf()\n");
		Panic = TRUE;
		return ZERO;        // trop petit pour TEND TEND
		}
	long imax = (long)(sz / sizeof(tokenbyte));
	long i = ZERO;          
	tokenbyte *tokens = **pp_X;                                          
	for(long i = 0; i < imax - 1; i++) {                          
		if(tokens[i] == TEND && tokens[i + 1] == TEND) return i;  
		i++;          
		}
	BPPrintMessage(0,odError,"=> Err 4 LengthOf()\n");
	Panic = TRUE;
	return ZERO;                                                             
	}                                                                                      

long CopyBuf(tokenbyte ***pp_X,tokenbyte ***pp_Y) {	// Copy X to Y
	long length;
	Size blocksize,maxsize;
	tokenbyte *ptr1,*ptr2;
	Size oldsize;

	length = LengthOf(pp_X);
	blocksize = (length + 2L) * sizeof(tokenbyte);
	if(*pp_X == NULL) {
		BPPrintMessage(0,odError,"=> Err. CopyBuf(). *pp_X = NULL");
		return(ABORT);
		}
	maxsize = oldsize = MyGetHandleSize((Handle)*pp_X);
	if(maxsize <= blocksize) {
		BPPrintMessage(0,odError,"=> Err. CopyBuf(). maxsize (%ld) <= blocksize (%ld)\n",(long)maxsize,(long)blocksize);
		return(ABORT);
	/*	maxsize = (blocksize * 3L) / 2L;
		MemoryUsed += (maxsize - oldsize);
		if(MemoryUsed > MaxMemoryUsed) {
			MaxMemoryUsed = MemoryUsed;
			}
		if(MySetHandleSize((Handle*)pp_X, maxsize) != OK) return(ABORT); */
		}
	if((*pp_Y) == NULL) {
		BPPrintMessage(0,odError,"=> Err. CopyBuf(). *pp_Y = NULL\n");
		return(ABORT);
		}
	maxsize = oldsize = MyGetHandleSize((Handle)*pp_Y);
	if(maxsize <= blocksize) {
		maxsize = (blocksize * 3L) / 2L;
		MemoryUsed += (maxsize - oldsize);
		if(MemoryUsed > MaxMemoryUsed) {
			MaxMemoryUsed = MemoryUsed;
			}
	//	BPPrintMessage(0,odInfo,"CopyBuf(). maxsize = %ld, blocksize = %ld\n",(long)maxsize,(long)blocksize);
		if(MySetHandleSize((Handle*)pp_Y,maxsize) != OK) return(ABORT);
		}
	ptr1 = &(**pp_X)[0]; ptr2 = &(**pp_Y)[0];
	memmove(ptr2, ptr1, blocksize);
//	BPPrintMessage(0,wInfo,"Moved buffer size %ld to %ld\n",oldsize,maxsize);
	return(length);
	}


int SelectionToBuffer(int sequence,int noreturn,int w,tokenbyte ***pp_X,
	long *p_end,int mode) {
	char c,*p1,*p2,**ptr,**p_buff,***pp_buff;
	p_context *p_plx,*p_prx;
	int i,notargument,meta=0,rep,ret;
	long origin,end,length;
	tokenbyte **p_ti;

	if(!CompiledPt) {
		if((rep=CompilePatterns()) != OK) return(rep);
		}
	rep = MISSED;
	MyDisposeHandle((Handle*)pp_X);
	pp_buff = &p_buff; p_buff = NULL;
	if(!Editable[w]) return(MISSED);
	TextGetSelection(&origin,&end,TEH[w]);
	*p_end = end;
	SelectOn = TRUE;

POSITION:
	while(MySpace(c=GetTextChar(w,origin))) {
		origin++;
		if(origin == end) {
			SelectOn = FALSE;
			return(MISSED);
			}
		if(origin > end) {
			SelectOn = FALSE;
			BPPrintMessage(0,odError,"=> SelectionToBuffer error 1, origin = %ld, end = %ld\n",origin,end);
			return(MISSED);
			}
		}
	if(GetTextChar(w,origin) == '[') {
		while((c=GetTextChar(w,origin)) != ']') {
		//	BPPrintMessage(0,odInfo,"(%c)",c);
			origin++;
			if(origin >= end) {
				SelectOn = FALSE;
				Panic = TRUE;
				BPPrintMessage(0,odError,"=> SelectionToBuffer error 2, can't find ']‘\n");
				return(MISSED);
				}
			}
		origin++; goto POSITION;
		}
	if(origin >= end) {
		SelectOn = FALSE;
			BPPrintMessage(0,odError,"=> SelectionToBuffer error 3, origin = %ld, end = %ld\n",origin,end);
		return(MISSED);
		}
	length = end - origin + 4L;
	if((ptr = (char**) GiveSpace((Size)(length * sizeof(char)))) == NULL) {
		rep = ABORT;
		BPPrintMessage(0,odError,"=> Err. SelectionToBuffer(). ptr == NULL");
		goto SORTIR;
		}
	*pp_buff = ptr;
	if(ReadToBuff(YES,noreturn,w,&origin,end,pp_buff) != OK) goto BAD;

	*p_end = origin;
	p1 = **pp_buff; p2 = p1; i = 0; ret = FALSE;
	// OPTIMIZE? Is all of this "re-checking" necessary? Look at ReadToBuff() - akozar
	// We'll check it later - BB
	while(((*p2) != '\0') && (ret || (*p2) != '\r')) {
		if(!MySpace((*p2))) ret = FALSE;
		p2++;
		if(++i > length) {
			BPPrintMessage(0,odError,"=> Err. SelectionToBuffer(). i > length");
			MyDisposeHandle((Handle*)pp_buff);
			SelectOn = FALSE;
			Panic = TRUE;
			return(MISSED);
			}
		} 
	if(p1 == p2) {
		goto BAD;
		}
	// jbolmem = Jbol;
	notargument = TRUE;
	// BPPrintMessage(1,odInfo,"@@@ Encode\n");
	p_ti = Encode(&Gram,sequence,notargument,0,0,&p1,&p2,p_plx,p_prx,&meta,0,NULL,FALSE,&rep);
	MyDisposeHandle((Handle*)pp_buff);
	if(p_ti == NULL) {
		SelectOn = FALSE;
		if(EmergencyExit) return(ABORT);
		else {
			if(rep == OK) return(MISSED);
			else return(rep);
			}
		}
	*pp_X = p_ti;
	SelectOn = FALSE;
	return(OK);

	BAD:
	MyDisposeHandle((Handle*)pp_buff);

	SORTIR:
	if(!ScriptExecOn) {
		BPPrintMessage(0,odError,"=> No data selected\n");
		}
	else {
		PrintBehind(wTrace,"No data selected.\n");
		}
	SelectOn = FALSE;
	return(rep);
	}


int ReadToBuff(int nocomment,int noreturn,int w,long *p_i,long im,char ***pp_buff) {
// Read Text buffer
	int first;
	long j,size,k,length;
	char c,oldc,**ptr;

	Message[0] = '\0'; // This message will be displayed in AnalyzeSelection()
	size_t len = 0;
	if(*pp_buff == NULL) {
		BPPrintMessage(0,odError,"=> Err. ReadToBuff(). *pp_buff == NULL");
		return(ABORT);
		}
	size = (long) MyGetHandleSize((Handle)*pp_buff);
	size = (long) (size / sizeof(char)) - 1L;
	if(size < 2L) {
		BPPrintMessage(0,odError,"=> Err. ReadToBuff(). size < 2 ");
		return(ABORT);
		}
	if(*p_i >= im) return(MISSED);
	first = TRUE; oldc = '\0';
	if(stop(0,"ReadToBuff") != OK) return ABORT;
//	BPPrintMessage(1,odInfo,"@@@ i = %ld, im = %ld\n",*p_i,im);
	if(Create_set) {
		if(UnitfilePtr != NULL) fclose(UnitfilePtr);
		UnitfilePtr = NULL;
		if(TabfilePtr != NULL) fclose(TabfilePtr);
		TabfilePtr = NULL;
		if(TsvFilePtr != NULL) fclose(TsvFilePtr);
		TsvFilePtr = NULL;
		Create_unit_tab_tsv_files();
		}
	for(j=*p_i,k=0; j < im; j++) {
		c = GetTextChar(w,j);
		if(len < MAXLIN - 1) Message[len++] = c;
		if(nocomment && c == '*' && oldc == '/') {
			// Skip C-type remark
			oldc = '\0'; j++; k--;
			while(TRUE) {
				c = GetTextChar(w,j);
				if(j >= im) {
					c = '\r';
					break;
					}
				if(c == '/' && oldc == '*') {
					j++;
					c = GetTextChar(w,j);
					break;
					}
				oldc = c;
				j++;
				}
			}
		if(c == '\r' || c == '\n') {
			if(first || noreturn) continue;
			else break;
			}
		if(c == '\r') {
			c = ' ';
			}
		oldc = c;
		first = FALSE;
		c = Filter(c);
		if(Create_set && UnitfilePtr != NULL) fputc(c,UnitfilePtr);
	//	BPPrintMessage(1,odInfo,"%c",c);
		if(((c != '\r' && c != '\n') || noreturn)) (**pp_buff)[k++] = c;
		if(k >= size) {
			if(ThreeOverTwo(&size) != OK) {
				*p_i = ++j;
				if(!ScriptExecOn) BPPrintMessage(0,odError,"Too long paragraph in selection");
				else PrintBehind(wTrace,"Too long paragraph in selection. Aborted.\n");
				return(MISSED);
				}
			ptr = *pp_buff;
			if((ptr = (char**) IncreaseSpace((Handle)ptr)) == NULL) {
				*p_i = ++j;
				return(ABORT);
				}
			*pp_buff = ptr;
			}
		}
	(**pp_buff)[k] = '\0';
	Message[len] = '\0';
	*p_i = ++j;

	CLEAN:
	length = MyHandleLen(*pp_buff);
	if(length > 0 && ((c=(**pp_buff)[length-1]) == 10 || MySpace(c))) {
		(**pp_buff)[length-1] = '\0';
		goto CLEAN;
		}
	return(OK);
	}

void Create_unit_tab_tsv_files() {
	char thename[MAXNAME];
	const char *base = PathToMidiFile;
	size_t base_len = strlen(base);
	if(UnitfilePtr != NULL) return;
	SetMidiFileNr++;
	snprintf(thename,sizeof(thename),"%d.txt",SetMidiFileNr);
	// BPPrintMessage(1,odInfo,"@@ SetMidiFileNr = %d\n",SetMidiFileNr);
	int need_slash = (base_len > 0 && base[base_len - 1] == '/') ? 0 : 1;
	size_t total = base_len + (need_slash ? 1 : 0) + strlen(thename) + 1;
	char *path_unit = (char *)malloc(total);
	char *p_unit = path_unit;
	memcpy(p_unit, base, base_len); p_unit += base_len;
	if(need_slash) *p_unit++ = '/';
	memcpy(p_unit,thename,strlen(thename) + 1); // includes '\0'
	// BPPrintMessage(1,odInfo,"\npath = %s\n",path_unit);
	UnitfilePtr = fopen(path_unit, "w");
	if(UnitfilePtr == NULL) {
		BPPrintMessage(0,odError,"=> Error creating %s: %s\n", path_unit, strerror(errno));
	   return;
		}
	else if(SetMidiFileNr == 1) BPPrintMessage(1,odInfo,"Copying polymetric expressions to files, starting with %s\n",path_unit);

	// Create the tab file
	snprintf(thename,sizeof(thename),"%d.tab",SetMidiFileNr);
	size_t total_tab = base_len + (need_slash ? 1 : 0) + strlen(thename) + 1;
	char *path_tab = (char *)malloc(total_tab);
	char *p_tab = path_tab;
	memcpy(p_tab, base, base_len);
	p_tab += base_len;
	if(need_slash) *p_tab++ = '/';
	memcpy(p_tab,thename,strlen(thename) + 1); // includes '\0'
	// BPPrintMessage(1,odInfo,"\npath_tab = %s\n",path_tab);
	TabfilePtr = fopen(path_tab, "w");

	// Create the tsv file
	snprintf(thename,sizeof(thename),"%d.tsv",SetMidiFileNr);
	size_t total_tsv = base_len + (need_slash ? 1 : 0) + strlen(thename) + 1;
	char *path_tsv = (char *)malloc(total_tsv);
	char *p_tsv = path_tsv;
	memcpy(p_tsv, base, base_len);
	p_tsv += base_len;
	if(need_slash) *p_tsv++ = '/';
	memcpy(p_tsv,thename,strlen(thename) + 1); // includes '\0'
	TsvFilePtr = fopen(path_tsv, "w");
	fprintf(TsvFilePtr, "time\tnote\tevent\tsize\tsource\tstatus\tdata1\tdata2\tchannel\n");
	TabfileStart = -1L;
	return;
	}