// Interaction.c (BP3)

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

// Interaction file (2026-12-04)
// A "-in" file (option "-in FILE", named on top of a grammar or data as "-in.NAME") assigns tasks to MIDI messages received
// in real time: "IN Quit F5 channel 15", "IN Param K9 = controller #0 channel 15", etc. It is the "-in" file of BP2, whose
// loader (LoadInteraction()) had not been ported to BP3: the file was ignored.
// Each line is a script instruction executed by ExecScriptLine() with window wInteraction. The tasks are performed by
// HandleInputEvent(), Ctrl_adjust() and ChangeStatus() (MIDIstuff.c) when a MIDI input is open (Interactive).
// Instructions which have no effect in BP3 are reported and ignored (InteractionAllowed()).
// 2026-12-04 Also implemented here: "IN On NOTE channel C do INSTRUCTION" (OnKeyAdd(), OnKeyReceived(), OnKeyExecute()),
// synchronisation tags <<Wx>> (SynchroTagWaits()) and "Synchronize start" (SynchronizeStartWait()), which use the waits of
// "_script(wait for NOTE channel C)" (AddKeyWait()), checked when the events are sent (check_stop_instructions(), CsRTScripts()).
// CompileGrammar() resets the parameters Kx (ParamChan[]), so the file is applied again after each compilation (CompileCheck()).

#ifndef _H_BP3
#include "-BP3.h"
#endif

#include "-BP3decl.h"

static int InteractionAppliedOnce = FALSE;
#define MAXINTERACTIONLINES 1000
static char InteractionLineIgnored[MAXINTERACTIONLINES]; // Lines ignored the first time, skipped silently afterwards

// "IN On NOTE channel C do INSTRUCTION": instruction (*p_Script)[script] executed when the key is pressed
#define MAXONKEY 128
typedef struct {
	int key,chan,script;
	} OnKeyType;
static OnKeyType OnKey[MAXONKEY];
static int NumberOnKey = 0;
// Instructions to be executed, queued by the MIDI thread (OnKeyReceived()) and executed by the main thread (OnKeyExecute())
#define ONKEYQUEUE 64
static int OnKeyQueue[ONKEYQUEUE];
static volatile int OnKeyQueueIn = 0, OnKeyQueueOut = 0;
static int SaidNoKeyTag[MAXWAIT+1];
static int SaidNoStartKey = FALSE;
// 2026-12-05 Keys used by the lines of the file while it is applied (ApplyInteraction()), so that a key given to two
// instructions is reported with both lines: CheckUsedKey() (ScriptUtils.c) calls InteractionKeyTaken() and InteractionKeyConflict()
static int ApplyingInteraction = FALSE;
static char *InteractionCurrentLine = NULL;

// 2026-12-17 Problems of the interaction file (lines ignored), shown by the window of the performance rather than written to the trace:
// with a trace file (option --traceout, given by the interface), InteractionProblem() keeps them and writes them to the file "X_interaction"
// (InteractionfileName, set by CreateStopFile() after the first ApplyInteraction()), read by time_poll.php and produce.php.
// Without a trace file (command line, bptest.sh), they are printed as before with "=> Interaction file: " - Claude
#define MAXINTERACTIONPROBLEMS 100
char InteractionfileName[500] = {0};
static char *InteractionProblemText[MAXINTERACTIONPROBLEMS];
static int InteractionProblems = 0;
static int InteractionReported = FALSE; // A problem of the current line has been reported: ApplyInteraction() adds no other message

static void InteractionProblemWrite(const char* text) {
	FILE* ptr;
	if(InteractionfileName[0] == '\0') return;
	ptr = my_fopen(1,InteractionfileName,"a");
	if(ptr == NULL) return;
	fprintf(ptr,"%s\n",text);
	my_fclose(ptr);
	return;
	}

void InteractionProblem(const char* format,...) {
	char text[MAXLIN];
	va_list args;
	va_start(args,format);
	vsnprintf(text,sizeof(text),format,args);
	va_end(args);
	if(ApplyingInteraction) InteractionReported = TRUE;
	if(gOptions.outputFiles[ofiTraceFile].name == NULL) {
		BPPrintMessage(0,odWarning,"=> Interaction file: %s\n",text);
		return;
		}
	if(InteractionProblems < MAXINTERACTIONPROBLEMS && (InteractionProblemText[InteractionProblems] = (char*) malloc(strlen(text) + 1)) != NULL)
		strcpy(InteractionProblemText[InteractionProblems++],text);
	InteractionProblemWrite(text);
	return;
	}

void InteractionProblemsFlush(void) {
	// Called by CreateStopFile() once InteractionfileName is known: writes the problems found before
	int i;
	for(i = 0; i < InteractionProblems; i++) InteractionProblemWrite(InteractionProblemText[i]);
	return;
	}
static char *KeyOwner[MAXCHAN+1][MAXKEY+1];	// Copy of the line that took each key, NULL if free
static int ConflictKey = -1, ConflictChan = -1;

static void FreeKeyOwners(void) {
	int ch,k;
	for(ch=0; ch <= MAXCHAN; ch++) for(k=0; k <= MAXKEY; k++) {
		if(KeyOwner[ch][k] != NULL) free(KeyOwner[ch][k]);
		KeyOwner[ch][k] = NULL;
		}
	}

void InteractionKeyTaken(int key,int chan) {
	char *copy;
	if(!ApplyingInteraction || InteractionCurrentLine == NULL) return;
	if(key < 0 || key > MAXKEY || chan < 0 || chan > MAXCHAN || KeyOwner[chan][key] != NULL) return;
	if((copy = (char*) malloc(strlen(InteractionCurrentLine) + 1)) == NULL) return;
	strcpy(copy,InteractionCurrentLine);
	KeyOwner[chan][key] = copy;
	}

const char* InteractionKeyOwner(int key,int chan) {
	// 2026-12-17 Line that took the key, for the groups of pads (PadGroups.c)
	if(key < 0 || key > MAXKEY || chan < 0 || chan > MAXCHAN) return(NULL);
	return(KeyOwner[chan][key]);
	}

int InteractionKeyConflict(int key,int chan) {
	// TRUE if the conflict is reported by ApplyInteraction(), which names the line that took the key
	if(!ApplyingInteraction) return(FALSE);
	ConflictKey = key; ConflictChan = chan;
	return(TRUE);
	}

int StartsWithNoCase(const char* line,const char* word) {
	// TRUE if 'line' starts with 'word', case ignored (strncasecmp() is not available with every compiler, e.g. on Windows)
	for(; *word != '\0'; line++, word++)
		if(tolower((unsigned char) *line) != tolower((unsigned char) *word)) return FALSE;
	return TRUE;
	}

// All tasks controlled by MIDI keys or controllers are free: "Chan" = -1 (the handlers check Chan > 0, and the
// instructions of an interaction file check Chan != -1 to tell that a task is already assigned)
int ResetInteraction(void) {
	int i;
	DeriveFurtherChan = ResetWeightChan = PlayChan = RepeatChan = EndRepeatChan = EverChan = QuitChan
		= MuteOnChan = MuteOffChan = UseEachSubChan = SetTimeChan = StriatedChan = TclockChan = SkipChan
		= NoConstraintChan = AgainChan = SynchronizeStartChan = SpeedChan = -1;
	for(i=0; i <= MAXWAIT; i++) {
		WaitChan[i] = -1;
		SaidNoKeyTag[i] = FALSE;
		}
	SaidNoStartKey = FALSE;
	NumberOnKey = 0;
	PadGroupsReset(); // 2026-12-17 "IN Choose K11 K12 ... = pads 0 to 7 channel 1" (PadGroups.c)
	InstrumentControlReset(); // 2026-12-12 "IN Volume instrument N = controller #C channel M", "IN Pan instrument N..." and "IN Reverb instrument N..."
	MIDIQuitRequested = PlayAgainRequested = FALSE;
	return(OK);
	}

// Instructions that an interaction file may contain. Others are reported and ignored: instructions that are not
// interactions (Beep, Produce...) and "IN wait for", which is meant for _script().
int InteractionAllowed(int instr) {
	switch(instr) {
		case 1: case 2: case 3: case 88: // Note conventions, used to read the following lines
		case 91:	// IN Start play (with Synchronize start)
		case 98:	// IN set tempo controller
		case 103:	// IN Play again item
		case 104:	// IN Synchro tag Wx
		case 129: case 130: // Synchronize start OFF/ON
		case 161:	// IN On NOTE channel C do INSTRUCTION
		case 188: case 189: // IN Mute ON/OFF
		case 194:	// IN Synchronize start ON-OFF
		case 15:	// Velocity param Kx = note channel
		case 105:	// Control param Kx = #controller channel
		case 89:	// IN Derive further
		case 90:	// IN Reset weights
		case 92:	// IN Repeat 'v' times
		case 93:	// IN End repeat
		case 94:	// IN Repeat forever
		case 95:	// IN Quit
		case 96:	// IN Use each substitution
		case 99:	// IN Set computation time to 'v'
		case 100:	// IN Smooth-striated time
		case 101:	// IN Use-ignore object constraints
		case 102:	// IN Skip next item
		case 106:	// IN Min ... tick in ... s ... max ... (adjust tempo)
		case 196:	// IN Volume instrument N = controller #C channel M (2026-12-12)
		case 197:	// IN Pan instrument N = controller #C channel M (2026-12-12)
		case 198:	// IN Reverb instrument N = controller #C channel M (2026-12-12)
			return(TRUE);
		}
	return(FALSE);
	}

// Applies the interaction file loaded in TEH[wInteraction] (LoadedIn). Messages are shown the first time only.
int ApplyInteraction(void) {
	char **p_line,**p_keyon[MAXCHAN+1],c;
	long pos,posmax,posdir;
	int i,j,r,gap,changed,keep,quote,verbose,noteconventionmem,set,ignored,iline;
	Handle ptr;

	if(!LoadedIn) return(OK);
	verbose = !InteractionAppliedOnce;
	InteractionAppliedOnce = TRUE;
	ResetInteraction();
	for(i=1; i <= MAXCHAN; i++) {
		if((p_keyon[i] = (char**) GiveSpace((Size)(MAXKEY+1)*sizeof(char))) == NULL) return(ABORT);
		for(j=0; j <= MAXKEY; j++) (*p_keyon[i])[j] = 0;
		}
	noteconventionmem = NoteConvention;
	FreeKeyOwners();
	ApplyingInteraction = TRUE;
	set = ignored = 0; iline = -1;
	r = OK;
	p_line = NULL;
	pos = ZERO; posmax = GetTextLength(wInteraction);
	while(ReadLine(NO,YES,wInteraction,&pos,posmax,&p_line,&gap) == OK) {
		iline++;
		if(p_line == NULL || (*p_line)[0] == '\0') continue;
		if(verbose) {
			if(iline < MAXINTERACTIONLINES) InteractionLineIgnored[iline] = FALSE;
			}
		else if(iline < MAXINTERACTIONLINES && InteractionLineIgnored[iline]) continue;
		// Remove a "//" comment at the end of the line (not between quotes)
		quote = FALSE;
		for(i=0; (c=(*p_line)[i]) != '\0'; i++) {
			if(c == '"') quote = !quote;
			if(!quote && c == '/' && (*p_line)[i+1] == '/') {
				(*p_line)[i] = '\0'; break;
				}
			}
		i = MyHandleLen(p_line) - 1;
		while(i >= 0 && MySpace((*p_line)[i])) (*p_line)[i--] = '\0';
		if((*p_line)[0] == '\0') continue;
		// Header of the file ("BP2 script") and names of other files
		if(StartsWithNoCase(*p_line,"BP2 script") || StartsWithNoCase(*p_line,"BP3 script")) continue;
		if((*p_line)[0] == '-' || (*p_line)[0] == '+') continue;
		GlossaryNumbersInLine(&p_line); // 2026-12-18 Names of numbers defined by the glossary of the project, e.g. "colour Green" with -gl.AKAI_APCmini (Glossary.c)
		InteractionIgnored = FALSE;
		posdir = -1L; changed = keep = 0;
		ConflictKey = ConflictChan = -1;
		InteractionCurrentLine = *p_line;
		InteractionReported = FALSE;
		// 2026-12-17 "IN Choose K11 K12 ... = pads 0 to 7 channel 1 colour 21": group of pads choosing one parameter (PadGroups.c)
		r = PadGroupLine(p_keyon,*p_line,verbose);
		if(r == MISSED)
		// 2026-12-17 "Volume V1 = D1 dB, V2 = D2 dB controller #C channel M" (or "Reverb ..."): range of a controller of instruments, spaces ignored
			r = InstrumentRangeLine(*p_line,verbose);
		if(r == MISSED)
		// 2026-12-29 "IN Light sides = controller #48 channel 1", "IN Blackout = pad 56 channel 1", "IN Cue flash = pad 57 channel 1" (DMX.c)
			r = DMXControlLine(p_keyon,*p_line,verbose);
		if(r == ABORT) {
			InteractionCurrentLine = NULL;
			ignored++;
			if(verbose && iline < MAXINTERACTIONLINES) InteractionLineIgnored[iline] = TRUE;
			r = OK;
			continue;
			}
		if(r == OK) {
			InteractionCurrentLine = NULL;
			set++;
			continue;
			}
		r = ExecScriptLine(p_keyon,wInteraction,FALSE,FALSE,p_line,ZERO,&posdir,&changed,&keep);
		InteractionCurrentLine = NULL;
		if(r == EXIT) goto QUIT;
		if(r != OK || InteractionIgnored) {
			ignored++;
			if(verbose && iline < MAXINTERACTIONLINES) InteractionLineIgnored[iline] = TRUE;
			if(verbose && !InteractionReported) {
				if(ConflictKey >= 0) {
					char keyname[MAXLIN];
					PrintThisNote(-1,ConflictKey,ConflictChan,wInteraction,keyname);
					if(ConflictChan >= 0 && ConflictChan <= MAXCHAN && ConflictKey <= MAXKEY && KeyOwner[ConflictChan][ConflictKey] != NULL)
						InteractionProblem("« %s » ignored, because key %s is already used by « %s »",*p_line,keyname,KeyOwner[ConflictChan][ConflictKey]);
					else InteractionProblem("« %s » ignored, because key %s is already used by another instruction",*p_line,keyname);
					}
				else if(r == OK) InteractionProblem("« %s » has no effect in BP3, ignored",*p_line);
				else InteractionProblem("« %s » is not a valid instruction, ignored",*p_line);
				}
			r = OK;
			continue;
			}
		set++;
		if(verbose && TraceMIDIinteraction) BPPrintMessage(0,odInfo,"Interaction: %s\n",*p_line);
		}
	r = OK;
	DMXControlsApplied(); // 2026-12-29 Faders and pads of the lights (DMX.c)
	ControllerValuesApplied(); // 2026-12-17 K parameters get the last value of their controller, since the compilation resets them (PadGroups.c)
	if(verbose) FadersRequest(); // 2026-12-17 Positions of the faders of the controller (APC mini mk2), before the lights of the pads (PadGroups.c)
	PadGroupsApplied(); // 2026-12-17 Parameters and lights of the groups of pads
	if(verbose) {
		BPPrintMessage(0,odInfo,"👉 Interaction file « %s »: %d instruction(s) set",FileName[wInteraction],set);
		if(ignored > 0) BPPrintMessage(0,odInfo,", %d ignored",ignored);
		BPPrintMessage(0,odInfo,"\n");
		// 2026-12-30 With OSC input (option "--osc-in"), OSC messages perform these tasks without any MIDI input - fixed by Claude
		if(!rtMIDI && !OSCInputOn()) BPPrintMessage(0,odInfo,"👉 These interactions only act on messages received in real time (MIDI input or OSC input)\n");
		// 2026-12-30 "Compute while playing" has no effect in real-time Csound, SuperCollider and OSC (CsoundRT), where each item is computed once the lines of the previous one have been sent - fixed by Claude
		else if(CsoundRT) BPPrintMessage(0,odInfo,"👉 Changes of parameters (K1, K2...) and tempo made by keys and controllers are heard in the next item\n");
		else if(ComputeWhilePlay) BPPrintMessage(0,odInfo,"👉 “Compute while playing” is on: items may be made long before they are heard, and so are the changes made by the keys and controllers. For a prompt response, turn it off and set a short “Max advance time” (e.g. 1 second)\n");
		}

QUIT:
	ApplyingInteraction = FALSE;
	InteractionCurrentLine = NULL;
	FreeKeyOwners();
	MyDisposeHandle((Handle*)&p_line);
	NoteConvention = noteconventionmem;
	for(i=1; i <= MAXCHAN; i++) {
		ptr = (Handle) p_keyon[i];
		MyDisposeHandle(&ptr);
		p_keyon[i] = NULL;
		}
	return(r);
	}


// Registers a wait for a key (as "_script(wait for NOTE channel C)", instruction 97) at 'time' (microseconds of the performance).
// It is released by the key (HandleInputEvent()) and described in the window of the performance as "note NOTE channel C".
int AddKeyWait(int key,int chan,unsigned long time) {
	int i,j;
	for(j = 1; j <= Jinscript; j++) { // Already there
		if((*p_INscript)[j].key == key && (*p_INscript)[j].chan == chan && (*p_INscript)[j].scriptline == 97 && (*p_INscript)[j].time == time) return(OK);
		}
	for(j = 1; j <= Jinscript; j++) { // Free space
		if((*p_INscript)[j].chan == -1) break;
		}
	if(j > Jinscript) {
		j = Jinscript + 1;
		if(++Jinscript >= Maxinscript) {
			if((p_INscript = (INscripttype**) IncreaseSpace((Handle)p_INscript)) == NULL) return(ABORT);
			Maxinscript = MyGetHandleSize((Handle)p_INscript) / sizeof(INscripttype);
			for(i = Jinscript; i < Maxinscript; i++) (*p_INscript)[i].chan = -1;
			}
		}
	(*p_INscript)[j].key = key;
	(*p_INscript)[j].chan = chan;
	(*p_INscript)[j].scriptline = 97;
	(*p_INscript)[j].time = time;
	(*p_INscript)[j].order = EventOrder; (*p_INscript)[j].itemorder = ItemEventOrder; (*p_INscript)[j].waiting = FALSE; // 2026-12-30
	if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"[%d] Waiting for key = %d chan = %d at time = %lu ms\n",j,key,chan,time / 1000L);
	return(OK);
	}

// Waits only make sense when MIDI messages can be received in real time
static int KeyWaitsPossible(void) {
	return((rtMIDI || CsoundRT) && Interactive && !MIDIfileOn);
	}

// Synchronisation tags <<Wx>> attached to object k (FillPhaseDiagram(), AttachObjectLists()): the performance waits for the key
// assigned to each tag by "IN Synchro tag Wx = NOTE channel C" when the object starts ('time' in microseconds), called by MakeSound()
int SynchroTagWaits(long k,unsigned long time) {
	p_list **ptag;
	int x,r;
	if((*p_ObjectSpecs)[k] == NULL) return(OK);
	for(ptag = WaitList(k); ptag != NULL; ptag = (**ptag).p) {
		x = (**ptag).x;
		if(x < 1 || x > MAXWAIT) continue;
		if(WaitChan[x] < 1) {
			if(!SaidNoKeyTag[x]) BPPrintMessage(0,odWarning,"=> Synchronisation tag <<W%d>> ignored: no key is assigned to it (IN Synchro tag W%d = NOTE channel C)\n",x,x);
			SaidNoKeyTag[x] = TRUE;
			continue;
			}
		if(!KeyWaitsPossible()) continue;
		if((r = AddKeyWait(WaitKey[x],WaitChan[x],time)) != OK) return(r);
		}
	return(OK);
	}

// "Synchronize start": each item waits for the key of "IN Start play" ('time' = its start, microseconds), called by MakeSound()
int SynchronizeStartWait(unsigned long time) {
	if(!SynchronizeStart || !KeyWaitsPossible()) return(OK);
	if(PlayChan < 1) {
		if(!SaidNoStartKey) BPPrintMessage(0,odWarning,"=> Synchronize start is on, but no key starts the items (IN Start play NOTE channel C)\n");
		SaidNoStartKey = TRUE;
		return(OK);
		}
	return(AddKeyWait(PlayKey,PlayChan,time));
	}

// "IN On NOTE channel C do INSTRUCTION" (DoScript(), instruction 161)
int OnKeyAdd(int key,int chan,int script) {
	int i;
	for(i = 0; i < NumberOnKey; i++)
		if(OnKey[i].key == key && OnKey[i].chan == chan && OnKey[i].script == script) return(OK);
	if(NumberOnKey >= MAXONKEY) {
		BPPrintMessage(0,odError,"=> Too many instructions 'IN On ... do' (max %d)\n",MAXONKEY);
		return(MISSED);
		}
	OnKey[NumberOnKey].key = key;
	OnKey[NumberOnKey].chan = chan;
	OnKey[NumberOnKey].script = script;
	NumberOnKey++;
	return(OK);
	}

// Called by HandleInputEvent() (MIDI thread) for a key pressed: queues the instructions assigned to it
int OnKeyReceived(int key,int chan) {
	int i,next,found;
	found = FALSE;
	for(i = 0; i < NumberOnKey; i++) {
		if(OnKey[i].key != key || OnKey[i].chan != chan) continue;
		next = (OnKeyQueueIn + 1) % ONKEYQUEUE;
		if(next == OnKeyQueueOut) break; // Queue full
		OnKeyQueue[OnKeyQueueIn] = OnKey[i].script;
		OnKeyQueueIn = next;
		found = TRUE;
		}
	return(found);
	}

// Called by stop() (main thread): executes the instructions queued by OnKeyReceived()
int OnKeyExecute(void) {
	static int busy = FALSE;
	int x,r,idummy;
	long jdummy;
	if(busy || OnKeyQueueOut == OnKeyQueueIn) return(OK);
	busy = TRUE;
	r = OK;
	while(OnKeyQueueOut != OnKeyQueueIn) {
		x = OnKeyQueue[OnKeyQueueOut];
		OnKeyQueueOut = (OnKeyQueueOut + 1) % ONKEYQUEUE;
		if(p_Script == NULL || x < 0 || (*p_Script)[x] == NULL) continue;
		if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"👉 Key received: executing « %s »\n",*((*p_Script)[x]));
		{ char text[200]; snprintf(text,sizeof(text),"Executing « %s »",*((*p_Script)[x])); InteractionReceived(text,FALSE); } // 2026-12-04 Shown in the window of the performance - Claude
		jdummy = 0L;
		ScriptReceived = TRUE; // 2026-12-30 See CsRTMidiMessage()
		r = ExecScriptLine(NULL,wScript,FALSE,TRUE,(*p_Script)[x],jdummy,&jdummy,&idummy,&idummy);
		ScriptReceived = FALSE;
		if(r == ABORT || r == EXIT) break;
		r = OK;
		}
	busy = FALSE;
	return(r);
	}

// Real-time MIDI, Csound, SuperCollider or OSC: once a key of "IN Play again item" has been received, the item being made is played once more
// Called by MakeSound() after the last performance of an item. In real-time MIDI, the events of the item are sent later than
// they are made (eventStack): when a key is assigned to "Play again item", the events of this item are sent first, so that the
// key applies to the item being heard. (Real-time Csound already waits at the end of each item until its lines have been sent.)
int TakePlayAgain(void) {
	if(AgainChan > 0 && rtMIDI && !CsoundRT && !MIDIfileOn && !PlayAgainRequested) {
		while(eventCount > 0L && !PlayAgainRequested) {
			if(MIDIflush(FALSE,FALSE) != OK) break;
			if(WaitNextMIDIevent(10L) != OK) break;
			}
		}
	if(!PlayAgainRequested) return(FALSE);
	PlayAgainRequested = FALSE;
	if(!(rtMIDI || CsoundRT) || MIDIfileOn) return(FALSE);
	if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"👉 Playing the item again (IN Play again item)\n");
	return(TRUE);
	}
