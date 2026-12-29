// PadGroups.c (BP3)

/*  This file is a part of Bol Processor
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

// 2026-12-17 Groups of pads choosing one option, with lights (by Claude)
// A line of an interaction file ("-in")
//     IN Choose K11 K12 K13 = pads 0 to 2 channel 1 colour 21
// makes a group of pads (MIDI keys 0, 1, 2 of channel 1): pressing a pad sets its parameter to 127 (PADVALUE) and the other
// parameters of the group to 0. Used as weights of rules (<K11> X --> ...), they choose which rule the next items use,
// as a clip launcher plays one clip per track. Pads may also be listed: "pads 0 8 16". The keyword "IN" is optional,
// "color" is accepted, the colour (0-127, default 21 = green) is the velocity of the NoteOn that lights a pad.
// The first choice of a group is the first pad whose parameter has a positive initial value (<K11=127>, else 127 by default).
//
// Lights (APC mini mk2 protocol: NoteOn of the pad's key, velocity = colour, channel = brightness or blinking):
// - the pad of the option being heard is lit at 100% (channel 7),
// - a pad pressed whose option is not yet heard blinks (channel 15, 1/4),
// - the other pads of the group are lit at 25% (channel 2).
// The change from blinking to solid is dated with the start of the first item derived after the pad was pressed
// (PadGroupsDerive() at the start of its derivation, PadGroupsStartItem() at the start of its performance), and sent at
// that date: in the MIDI queue of real-time Csound, SuperCollider and OSC (CsRTMidiLight()), in the event stack of real-time MIDI.
// Lights are sent to the MIDI outputs whose name is that of a MIDI input (the controller), and nothing else is sent to them
// (sendMIDIEvent(), instance PAD_LIGHT_INSTANCE). They are turned off at the end of the run (PadGroupsEnd()).
// 2026-12-20 With OSC input (OSCInput.c), each light is also sent as "/bp/light KEY STATE COLOUR" (STATE 0 off, 1 dim, 2 lit,
// 3 blinking) to the programs that sent OSC input, e.g. TouchOSC, whose layouts made by the interface light their pads
// (PadLightToOSC(), called by sendMIDIEvent() for the lights, or directly without real-time MIDI). Without real-time MIDI,
// dated lights go through the MIDI queue of real-time Csound, SuperCollider and OSC as well (CsRTMidiLight()).

#ifndef _H_BP3
#include "-BP3.h"
#endif

#include "-BP3decl.h"

#define MAXPADGROUPS 16
#define MAXGROUPPADS 64
#define PADVALUE 127
#define PADCOLOURDEFAULT 21
#define PADLIGHTSOLID 6		// MIDI channel 7: 100% brightness
#define PADLIGHTDIM 1		// MIDI channel 2: 25% brightness
#define PADLIGHTBLINK 14	// MIDI channel 15: blinking 1/4

typedef struct {
	int n;					// number of pads
	int chan;				// 1..16
	int colour;
	int key[MAXGROUPPADS];
	int param[MAXGROUPPADS];
	volatile int selected;	// pad chosen (MIDI thread), whose parameter is PADVALUE
	int derived;			// pad chosen when the derivation of the last item started
	int playing;			// pad of the option being heard
	volatile int userchose;	// a pad has been pressed
	volatile int dirty;		// lights to be sent by the main thread
	int sent[MAXGROUPPADS];	// brightness channel last sent to each pad, -1 if none (lights are sent only when they change)
	} PadGroup;

static PadGroup Group[MAXPADGROUPS], OldGroup[MAXPADGROUPS];
static int NumberPadGroups = 0, NumberOldGroups = 0;
static int LightsResolved = FALSE, NumberLightOutputs = 0, SaidNoLightOutput = FALSE, LightsSent = FALSE;
char PadLightOutput[MAXPORTS];	// TRUE for the outputs receiving the lights, read by sendMIDIEvent()
char ControllerOutput[MAXPORTS];	// TRUE for the outputs named as a MIDI input (a controller), receiving SysEx requests

static int PadParamValue(int k) {
	if(ParamValue[k] != INT_MAX) return(ParamValue[k]);
	if(ParamInit[k] != INT_MAX) return(ParamInit[k]);
	return(127);
	}

static int SameName(const char* a,const char* b) {
	for(; *a != '\0' && *b != '\0'; a++, b++)
		if(tolower((unsigned char) *a) != tolower((unsigned char) *b)) return(FALSE);
	return(*a == '\0' && *b == '\0');
	}

// Called by ResetInteraction(): the groups are made again by ApplyInteraction(), which keeps the choices of identical groups
int PadGroupsReset(void) {
	int i;
	if(NumberPadGroups > 0) {
		for(i = 0; i < NumberPadGroups; i++) OldGroup[i] = Group[i];
		NumberOldGroups = NumberPadGroups;
		}
	NumberPadGroups = 0;
	return(OK);
	}

int PadGroupsNumber(void) {
	return(NumberPadGroups);
	}

// 2026-12-29 Pads acting on the lights of the stage ("IN Blackout = pad ...", "IN Cue X = pad ...", see DMX.c): they are lit as the
// pads of the groups, dim, solid while their cue is playing, or blinking during a blackout. DMXPad() gives their states.
#define MAXLIGHTPADS 128
static int LightPadSent[MAXLIGHTPADS];		// brightness channel last sent, plus 1 (0 if none)
static int LightPadKey[MAXLIGHTPADS], LightPadColour[MAXLIGHTPADS];

static int NoPads(void) {
	int key,colour,state;
	return(NumberPadGroups == 0 && !DMXPad(0,&key,&colour,&state));
	}

// ---------------------------- Reading the line ----------------------------

static const char* PadSkipSpaces(const char* p) {
	while(*p == ' ' || *p == '\t' || *p == ',' || *p == '\r') p++;
	return(p);
	}

static const char* PadWord(const char* p,const char* word) {
	// Returns the position after 'word' (case ignored) if it is there, followed by a non-letter, else NULL
	p = PadSkipSpaces(p);
	if(!StartsWithNoCase(p,word)) return(NULL);
	p += strlen(word);
	if(isalpha((unsigned char) *p)) return(NULL);
	return(p);
	}

static const char* PadInt(const char* p,int* p_x) {
	long x;
	p = PadSkipSpaces(p);
	if(!isdigit((unsigned char) *p)) return(NULL);
	x = 0L;
	while(isdigit((unsigned char) *p)) {
		x = 10L * x + (*p - '0');
		if(x > 100000L) return(NULL);
		p++;
		}
	(*p_x) = (int) x;
	return(p);
	}

// Returns MISSED if the line is not "IN Choose ...", OK if it is set, ABORT if it is incorrect (reported)
int PadGroupLine(char*** p_keyon,const char* line,int verbose) {
	const char *p,*q;
	int i,j,k,n,np,from,to,chan,colour,key[MAXGROUPPADS],param[MAXGROUPPADS];
	PadGroup *g;

	p = PadSkipSpaces(line);
	if((q = PadWord(p,"IN")) != NULL) p = q;
	if((q = PadWord(p,"Choose")) == NULL) return(MISSED);
	p = q;
	n = 0;
	while(TRUE) {
		p = PadSkipSpaces(p);
		if(*p != 'K' && *p != 'k') break;
		if((q = PadInt(p + 1,&k)) == NULL) break;
		if(k < 1 || k >= MAXPARAMCTRL) {
			if(verbose) InteractionProblem("« %s » ignored: K%d is not a parameter (K1 to K%d)",line,k,MAXPARAMCTRL - 1);
			return(ABORT);
			}
		if(n >= MAXGROUPPADS) {
			if(verbose) InteractionProblem("« %s » ignored: more than %d parameters",line,MAXGROUPPADS);
			return(ABORT);
			}
		for(i = 0; i < n; i++) if(param[i] == k) {
			if(verbose) InteractionProblem("« %s » ignored: K%d is given twice",line,k);
			return(ABORT);
			}
		param[n++] = k;
		p = q;
		}
	if(n < 2) {
		if(verbose) InteractionProblem("« %s » ignored: a group needs at least two parameters, e.g. “IN Choose K11 K12 = pads 0 to 1 channel 1”",line);
		return(ABORT);
		}
	p = PadSkipSpaces(p);
	if(*p != '=') {
		if(verbose) InteractionProblem("« %s » ignored: “=” is missing after the parameters",line);
		return(ABORT);
		}
	p++;
	if((q = PadWord(p,"pads")) == NULL && (q = PadWord(p,"pad")) == NULL && (q = PadWord(p,"keys")) == NULL) {
		if(verbose) InteractionProblem("« %s » ignored: “pads” is missing after “=”",line);
		return(ABORT);
		}
	p = q;
	np = 0;
	while((q = PadInt(p,&from)) != NULL) {
		p = q;
		to = from;
		if((q = PadWord(p,"to")) != NULL) {
			if((q = PadInt(q,&to)) == NULL || to < from) {
				if(verbose) InteractionProblem("« %s » ignored: incorrect range of pads after %d",line,from);
				return(ABORT);
				}
			p = q;
			}
		for(k = from; k <= to; k++) {
			if(k > 127) {
				if(verbose) InteractionProblem("« %s » ignored: pad %d is not a MIDI key (0 to 127)",line,k);
				return(ABORT);
				}
			if(np >= MAXGROUPPADS) {
				if(verbose) InteractionProblem("« %s » ignored: more than %d pads",line,MAXGROUPPADS);
				return(ABORT);
				}
			for(i = 0; i < np; i++) if(key[i] == k) {
				if(verbose) InteractionProblem("« %s » ignored: pad %d is given twice",line,k);
				return(ABORT);
				}
			key[np++] = k;
			}
		}
	if(np != n) {
		if(verbose) InteractionProblem("« %s » ignored: %d parameters but %d pads",line,n,np);
		return(ABORT);
		}
	if((q = PadWord(p,"channel")) == NULL || (q = PadInt(q,&chan)) == NULL || chan < 1 || chan > MAXCHAN) {
		if(verbose) InteractionProblem("« %s » ignored: “channel 1..16” is missing or incorrect after the pads",line);
		return(ABORT);
		}
	p = q;
	colour = PADCOLOURDEFAULT;
	if((q = PadWord(p,"colour")) != NULL || (q = PadWord(p,"color")) != NULL) {
		if((q = PadInt(q,&colour)) == NULL || colour > 127) {
			if(verbose) InteractionProblem("« %s » ignored: the colour is a number from 0 to 127, or a name defined by the glossary of the project (e.g. « Green » in -gl.AKAI_APCmini)",line);
			return(ABORT);
			}
		p = q;
		}
	p = PadSkipSpaces(p);
	if(*p != '\0') {
		if(verbose) InteractionProblem("« %s » ignored: « %s » is not understood",line,p);
		return(ABORT);
		}
	if(NumberPadGroups >= MAXPADGROUPS) {
		if(verbose) InteractionProblem("« %s » ignored: more than %d groups of pads",line,MAXPADGROUPS);
		return(ABORT);
		}
	// Keys already used by other lines, or by other groups
	for(i = 0; i < np; i++) {
		if(p_keyon != NULL && p_keyon[chan] != NULL && (*p_keyon[chan])[key[i]]) {
			const char* owner = InteractionKeyOwner(key[i],chan);
			if(verbose) {
				if(owner != NULL) InteractionProblem("« %s » ignored, because pad %d channel %d is already used by « %s »",line,key[i],chan,owner);
				else InteractionProblem("« %s » ignored, because pad %d channel %d is already used by another instruction",line,key[i],chan);
				}
			return(ABORT);
			}
		}
	for(j = 0; j < NumberPadGroups; j++) for(i = 0; i < n; i++) for(k = 0; k < Group[j].n; k++) {
		if(Group[j].param[k] == param[i]) {
			if(verbose) InteractionProblem("« %s » ignored: K%d is already in another group",line,param[i]);
			return(ABORT);
			}
		}
	for(i = 0; i < np; i++) {
		if(p_keyon != NULL && p_keyon[chan] != NULL) (*p_keyon[chan])[key[i]] = TRUE;
		InteractionKeyTaken(key[i],chan);
		}
	g = &(Group[NumberPadGroups]);
	g->n = n;
	g->chan = chan;
	g->colour = colour;
	for(i = 0; i < n; i++) {
		g->key[i] = key[i];
		g->param[i] = param[i];
		}
	g->selected = g->derived = g->playing = 0;
	g->userchose = FALSE;
	for(i = 0; i < n; i++) g->sent[i] = -1;
	g->dirty = FALSE; // Lit by PadGroupsApplied() once all lines are read, after the request of the positions of the faders (FadersRequest())
	// The same group before ApplyInteraction() was called again (e.g. after a compilation): its choice is kept
	for(j = 0; j < NumberOldGroups; j++) {
		if(OldGroup[j].n != n || OldGroup[j].chan != chan) continue;
		for(i = 0; i < n; i++) if(OldGroup[j].key[i] != key[i] || OldGroup[j].param[i] != param[i]) break;
		if(i < n) continue;
		g->selected = OldGroup[j].selected;
		g->derived = OldGroup[j].derived;
		g->playing = OldGroup[j].playing;
		g->userchose = OldGroup[j].userchose;
		for(i = 0; i < n; i++) g->sent[i] = OldGroup[j].sent[i];
		break;
		}
	NumberPadGroups++;
	if(verbose && TraceMIDIinteraction)
		BPPrintMessage(0,odInfo,"Interaction: group of %d pads (keys %d to %d channel %d) choosing K%d to K%d\n",n,key[0],key[n-1],chan,param[0],param[n-1]);
	return(OK);
	}

// ---------------------------- Lights ----------------------------

static void PadLightsResolve(void) {
	// The outputs receiving the lights are those whose name is that of a MIDI input (the controller)
	int i,j;
	if(LightsResolved) return;
	LightsResolved = TRUE;
	NumberLightOutputs = 0;
	for(i = 0; i < MAXPORTS; i++) PadLightOutput[i] = ControllerOutput[i] = FALSE;
	if(!rtMIDI) return;
	for(i = 0; i < MaxOutputPorts && i < MAXPORTS; i++) {
		if(MIDIoutputname[i][0] == '\0' || MIDIoutputMissing[i]) continue; // 2026-12-20 Not connected (MIDIdriver.c)
		for(j = 0; j < MaxInputPorts && j < MAXPORTS; j++) {
			if(MIDIinputname[j][0] == '\0' || MIDIinputMissing[j]) continue;
			if(SameName(MIDIoutputname[i],MIDIinputname[j])) {
				// 2026-12-18 An output becomes "lights only" (no music) only if the interaction file has groups of pads:
				// otherwise a device used as input and output (e.g. a piano) lost the music as soon as a controller was assigned
				ControllerOutput[i] = TRUE;
				if(!NoPads()) PadLightOutput[i] = TRUE;
				NumberLightOutputs++;
				if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"👉 %s sent to MIDI output « %s »\n",!NoPads() ? "Lights of the pads and requests to the controller" : "Requests to the controller",MIDIoutputname[i]);
				break;
				}
			}
		}
	return;
	}

static int PadLightsPossible(void) {
	// TRUE if lights can be sent to MIDI outputs of the controller, or by OSC (2026-12-20)
	int osc;
	if(NoPads()) return(FALSE);
	osc = OSCInputOn();
	if(!rtMIDI) return(osc);
	PadLightsResolve();
	if(NumberLightOutputs == 0 && !osc && !SaidNoLightOutput) {
		SaidNoLightOutput = TRUE;
		BPPrintMessage(0,odInfo,"👉 The pads of the interaction file are not lit: to light them, add the controller as a MIDI output (same name as its input)\n");
		}
	return(NumberLightOutputs > 0 || osc);
	}

// 2026-12-20 Called by sendMIDIEvent() for each light (instance PAD_LIGHT_INSTANCE), and by PadLightNow() and CsRTSendMidiDue()
// without real-time MIDI: the light sent by OSC to the programs of the OSC input (TouchOSC)
void PadLightToOSC(int behaviour,int key,int colour) {
	int state;
	if(!OSCInputOn()) return;
	if(colour == 0) state = 0;					// off
	else if(behaviour < PADLIGHTSOLID) state = 1;	// 10 to 75% brightness
	else if(behaviour == PADLIGHTSOLID) state = 2;	// 100%
	else state = 3;								// pulsing or blinking
	OSCInputLight(key,state,colour);
	return;
	}

static int PadState(PadGroup* g,int i) {
	// Brightness channel of pad i
	if(i == g->playing) return(PADLIGHTSOLID);
	if(i == g->selected) return(PADLIGHTBLINK);
	return(PADLIGHTDIM);
	}

static void PadLightNow(int key,int behaviour,int colour) {
	unsigned char midiData[4];
	midiData[0] = NoteOn + behaviour;
	midiData[1] = key;
	midiData[2] = colour;
	if(rtMIDI) sendMIDIEvent(PAD_LIGHT_INSTANCE,0,OUTmidi,0,midiData,3,0); // Also sent by OSC (PadLightToOSC())
	else PadLightToOSC(behaviour,key,colour);
	return;
	}

static void PadGroupLightsNow(PadGroup* g) {
	int i,state;
	g->dirty = FALSE;
	for(i = 0; i < g->n; i++) {
		state = PadState(g,i);
		if(g->sent[i] == state) continue;
		PadLightNow(g->key[i],state,g->colour);
		g->sent[i] = state;
		}
	return;
	}

static void PadLightAt(int key,int behaviour,int colour,Milliseconds date) {
	// Sent at 'date' (ms) of the performance
	MIDI_Event e;
	if(CsoundRT) {
		CsRTMidiLight(key,behaviour,colour,((double) date) / 1000.);
		return;
		}
	e.time = 0;
	e.type = NORMAL_EVENT;
	e.status = NoteOn + behaviour;
	e.data1 = key;
	e.data2 = colour;
	if(MIDIflush(FALSE,FALSE) != OK) return;
	eventCount = SendToStack(e,date,PAD_LIGHT_INSTANCE,0,eventCount);
	CleanUpBuffer();
	return;
	}

static void LightPadsPoll(void) {
	int i,key,colour,state;
	for(i = 0; i < MAXLIGHTPADS && DMXPad(i,&key,&colour,&state); i++) {
		state = (state == 1) ? PADLIGHTDIM : (state == 2) ? PADLIGHTSOLID : PADLIGHTBLINK;
		if(LightPadSent[i] == state + 1 && LightPadKey[i] == key && LightPadColour[i] == colour) continue;
		LightPadSent[i] = state + 1;
		LightPadKey[i] = key;
		LightPadColour[i] = colour;
		if(!PadLightsPossible()) continue;
		PadLightNow(key,state,colour);
		LightsSent = TRUE;
		}
	return;
	}

// Called by stop() (main thread): lights of the groups whose choice changed
int PadGroupsPoll(void) {
	int i,j;
	if(NoPads()) return(OK);
	if(OSCInputLightsRefresh()) {
		// 2026-12-20 A new program sent OSC input (e.g. TouchOSC started after the performance): it gets all the lights
		for(j = 0; j < NumberPadGroups; j++)
			for(i = 0; i < Group[j].n; i++)
				if(Group[j].sent[i] >= 0) PadLightToOSC(Group[j].sent[i],Group[j].key[i],Group[j].colour);
		for(i = 0; i < MAXLIGHTPADS; i++)
			if(LightPadSent[i] > 0) PadLightToOSC(LightPadSent[i] - 1,LightPadKey[i],LightPadColour[i]);
		}
	LightPadsPoll();
	for(j = 0; j < NumberPadGroups; j++) {
		if(!Group[j].dirty) continue;
		if(!PadLightsPossible()) {
			Group[j].dirty = FALSE;
			continue;
			}
		PadGroupLightsNow(&(Group[j]));
		LightsSent = TRUE;
		}
	return(OK);
	}

// Called at the end of ApplyInteraction(): sets the parameters of each group (first choice, or the pad pressed), so that
// Ctrlinit() keeps them (ParamChan[] != -1, see Inits.c), and lights the pads
int PadGroupsApplied(void) {
	int i,j,k;
	PadGroup *g;
	for(j = 0; j < NumberPadGroups; j++) {
		g = &(Group[j]);
		if(!g->userchose) {
			g->selected = 0;
			for(i = 0; i < g->n; i++) if(PadParamValue(g->param[i]) > 0) {
				g->selected = i;
				break;
				}
			g->derived = g->playing = g->selected;
			}
		for(i = 0; i < g->n; i++) {
			k = g->param[i];
			ParamValue[k] = (i == g->selected) ? PADVALUE : 0;
			ParamChan[k] = g->chan;
			ParamKey[k] = ParamControl[k] = -1;
			}
		g->dirty = TRUE;
		}
	PadGroupsPoll();
	return(OK);
	}

// Called by HandleInputEvent() (MIDI thread) for a key pressed: TRUE if it is a pad of a group
int PadPressed(int key,int chan) {
	int i,j,k;
	PadGroup *g;
	char text[300],others[200];
	for(j = 0; j < NumberPadGroups; j++) {
		g = &(Group[j]);
		if(g->chan != chan) continue;
		for(i = 0; i < g->n; i++) if(g->key[i] == key) break;
		if(i >= g->n) continue;
		g->userchose = TRUE;
		if(i == g->selected) return(TRUE);
		for(k = 0; k < g->n; k++) ParamValue[g->param[k]] = (k == i) ? PADVALUE : 0;
		g->selected = i;
		g->dirty = TRUE;
		others[0] = '\0';
		for(k = 0; k < g->n; k++) {
			if(k == i) continue;
			if(strlen(others) > sizeof(others) - 10) {
				strcat(others,"...");
				break;
				}
			snprintf(others + strlen(others),sizeof(others) - strlen(others),"%sK%d",(others[0] == '\0') ? "" : " ",g->param[k]);
			}
		snprintf(text,sizeof(text),"K%d = %d, %s = 0 (pad %d channel %d)",g->param[i],PADVALUE,others,key,chan);
		InteractionReceived(text,FALSE);
		return(TRUE);
		}
	return(FALSE);
	}

// Called by Compute() at the start of the derivation of an item, after Ctrlinit(): the choices it uses
int PadGroupsDerive(void) {
	int j;
	for(j = 0; j < NumberPadGroups; j++) Group[j].derived = Group[j].selected;
	return(OK);
	}

// Called by MakeSound() at the start of the performance of an item ('t0' = its date in ms): the options it plays are lit at that date
int PadGroupsStartItem(Milliseconds t0) {
	int j,old,lights;
	PadGroup *g;
	if(NumberPadGroups == 0) return(OK);
	if(CsoundRT) lights = ((CsRTMidiTicksOn() || OSCInputOn()) && (CsRTDumping() || PadLightsPossible()));
	else lights = (!MIDIfileOn && PadLightsPossible());
	for(j = 0; j < NumberPadGroups; j++) {
		g = &(Group[j]);
		if(g->derived == g->playing) continue;
		old = g->playing;
		g->playing = g->derived;
		if(!lights) continue;
		PadLightAt(g->key[old],g->sent[old] = PadState(g,old),g->colour,t0);
		PadLightAt(g->key[g->playing],g->sent[g->playing] = PadState(g,g->playing),g->colour,t0);
		}
	return(OK);
	}

// Called at the end of the run, before the MIDI ports are closed: turns off the lights
int PadGroupsEnd(void) {
	int i,j;
	// Called after OSCInputClose(): the lights sent by OSC were turned off by PadGroupsEndOSC()
	if(!LightsSent || !rtMIDI || NoPads()) return(OK);
	PadLightsResolve();
	if(NumberLightOutputs == 0) {
		LightsSent = FALSE;
		return(OK);
		}
	for(j = 0; j < NumberPadGroups; j++)
		for(i = 0; i < Group[j].n; i++) {
			PadLightNow(Group[j].key[i],0,0);
			Group[j].sent[i] = -1;
			}
	for(i = 0; i < MAXLIGHTPADS; i++) if(LightPadSent[i] > 0) {
		PadLightNow(LightPadKey[i],0,0);
		LightPadSent[i] = 0;
		}
	LightsSent = FALSE;
	return(OK);
	}

// 2026-12-20 Called before OSCInputClose(): the lights sent by OSC are turned off (PadGroupsEnd() turns off those of MIDI outputs later)
int PadGroupsEndOSC(void) {
	int i,j;
	if(!LightsSent || !OSCInputOn()) return(OK);
	for(j = 0; j < NumberPadGroups; j++)
		for(i = 0; i < Group[j].n; i++) PadLightToOSC(0,Group[j].key[i],0);
	for(i = 0; i < MAXLIGHTPADS; i++) if(LightPadSent[i] > 0) PadLightToOSC(0,LightPadKey[i],0);
	return(OK);
	}


// ---------------------------- Positions of the faders ----------------------------

// 2026-12-17 Positions of the faders read at the start (by Claude)
// A MIDI controller says nothing about its faders until they move, so volume, pan, reverb and K values assigned to them by an
// interaction file kept their default values until then. The APC mini mk2 (Akai, "Communications Protocol v1.0") answers its
// "Introduction message" (SysEx F0 47 7F 4F 60 00 04 00 vH vL bug F7) with the positions of its 9 faders
// (F0 47 7F 4F 61 00 04 v1 ... v9 F7: the length bytes say 4, but 9 values follow), which are controllers #48 to #56 channel 1.
// FadersRequest(), called by the first ApplyInteraction() in real time when the interaction file assigns a controller, sends
// the request to the controller outputs (MIDI outputs named as a MIDI input, see PadLightsResolve()) and waits for the answer
// at most FADERSWAIT ms. ControllerSysExReceived() (MIDI thread, Linux: main thread) treats each value as a controller received.
// Other devices ignore this message, whose manufacturer is Akai.
// The values of the controllers assigned to K parameters are also remembered (ControllerValueReceived(), called by Ctrl_adjust()),
// and given again to these parameters by ControllerValuesApplied() after each compilation, which resets them: the faders
// are read before the grammar is compiled.

#define FADERSWAIT 500		// ms
#define FADERSMAX 9
#define FADERSFIRSTCTRL 48

static volatile int FadersAnswered = FALSE;
static char FadersText[300] = {0};
static volatile int LastControllerValue[MAXCHAN][128];
static int LastControllerInit = FALSE;

static void LastControllerReset(void) {
	int i,j;
	for(i = 0; i < MAXCHAN; i++) for(j = 0; j < 128; j++) LastControllerValue[i][j] = -1;
	LastControllerInit = TRUE;
	}

// Called by Ctrl_adjust() for each controller received
void ControllerValueReceived(int c0,int c1,int c2) {
	int chan;
	if((c0 & 0xF0) != ControlChange || c1 < 0 || c1 > 127) return;
	if(!LastControllerInit) LastControllerReset();
	chan = c0 & 0x0F;
	if(chan < MAXCHAN) LastControllerValue[chan][c1] = c2;
	return;
	}

// Called by ApplyInteraction(): the K parameters controlled by a controller get its last value
int ControllerValuesApplied(void) {
	int k,c,chan;
	if(!LastControllerInit) return(OK);
	for(k = 1; k < MAXPARAMCTRL; k++) {
		chan = ParamChan[k]; c = ParamControl[k];
		if(chan < 1 || chan > MAXCHAN || c < 0 || c > 127) continue;
		if(LastControllerValue[chan-1][c] >= 0) ParamValue[k] = LastControllerValue[chan-1][c];
		}
	return(OK);
	}

static int InteractionUsesControllers(void) {
	int k;
	if(CsRTGainsAssigned() || DMXFadersAssigned() || SpeedChan > 0) return(TRUE);
	for(k = 1; k < MAXPARAMCTRL; k++) if(ParamChan[k] != -1 && ParamControl[k] >= 0) return(TRUE);
	return(FALSE);
	}

// 2026-12-18 A SysEx message may arrive in pieces: CoreMIDI gave the answer of the APC mini mk2 in packets of 3 bytes
// ("F0 47 7F", "4F 61 00", ...), as USB MIDI carries it, and the first version, expecting the whole message in one packet,
// ignored it (and passed the pieces to HandleInputEvent()). ControllerSysExBytes() is given every packet of an input (MacOS),
// every SysEx event (Linux) or buffer (Windows): it returns FALSE if the packet is not part of a SysEx message, otherwise
// keeps its bytes until F7 and gives the whole message to ControllerSysExReceived().
#define SYSEXMAX 128
static unsigned char SysExBuffer[MAXPORTS][SYSEXMAX];
static int SysExLength[MAXPORTS];
static char InSysEx[MAXPORTS];

int ControllerSysExBytes(const unsigned char* data,int length,int index) {
	int i,b;
	if(data == NULL || length <= 0 || index < 0 || index >= MAXPORTS) return(FALSE);
	if(!InSysEx[index] && data[0] != 0xF0) return(FALSE);
	for(i = 0; i < length; i++) {
		b = data[i];
		if(b >= 0xF8) continue; // Real-time messages may come in the middle of a SysEx message
		if(b == 0xF0) {
			InSysEx[index] = TRUE;
			SysExLength[index] = 0;
			SysExBuffer[index][SysExLength[index]++] = b;
			continue;
			}
		if(!InSysEx[index]) continue;
		if(b == 0xF7) {
			if(SysExLength[index] < SYSEXMAX) SysExBuffer[index][SysExLength[index]++] = b;
			InSysEx[index] = FALSE;
			ControllerSysExReceived(SysExBuffer[index],SysExLength[index],index);
			continue;
			}
		if(b & 0x80) { // Another status byte: the message was cut
			InSysEx[index] = FALSE;
			continue;
			}
		if(SysExLength[index] < SYSEXMAX) SysExBuffer[index][SysExLength[index]++] = b;
		}
	return(TRUE);
	}

// Called by ControllerSysExBytes() with a whole SysEx message (MIDI thread on MacOS and Windows)
void ControllerSysExReceived(const unsigned char* data,int length,int index) {
	int i,n,v,effect;
	MIDI_Event e;
	char one[40];
	if(data == NULL || length < 8) return;
	if(data[0] != 0xF0 || data[1] != 0x47 || data[3] != 0x4F || data[4] != 0x61) return; // Akai APC mini mk2, answer to the introduction
	FadersText[0] = '\0';
	n = 0;
	InteractionReceivedQuiet(TRUE); // One message for all faders, below
	for(i = 7; i < length && n < FADERSMAX; i++) {
		v = data[i];
		if(v > 127) break; // 0xF7
		e.time = 0; e.type = NORMAL_EVENT;
		e.status = ControlChange; e.data1 = FADERSFIRSTCTRL + n; e.data2 = v;
		effect = (Interactive && Ctrl_adjust(&e,ControlChange,FADERSFIRSTCTRL + n,v) == OK);
		if(effect) {
			snprintf(one,sizeof(one),"%s#%d = %d",(FadersText[0] == '\0') ? "" : ", ",FADERSFIRSTCTRL + n,v);
			if(strlen(FadersText) + strlen(one) < sizeof(FadersText) - 1) strcat(FadersText,one);
			}
		n++;
		}
	InteractionReceivedQuiet(FALSE);
	if(n == 0) return;
	if(FadersText[0] == '\0') strcpy(FadersText,"none of them is used by the interaction file");
	{
		char text[400];
		snprintf(text,sizeof(text),"Positions of the faders: %s (controllers #%d to #%d channel 1)",FadersText,FADERSFIRSTCTRL,FADERSFIRSTCTRL + n - 1);
		InteractionReceived(text,FALSE);
	}
	FadersAnswered = TRUE;
	(void) index;
	return;
	}

// Called by the first ApplyInteraction(), before the lights of the pads are sent
int FadersRequest(void) {
	static int done = FALSE;
	static unsigned char intro[12] = {0xF0,0x47,0x7F,0x4F,0x60,0x00,0x04,0x00,0x01,0x00,0x00,0xF7};
	int t;
	if(done || !rtMIDI || !Interactive) return(OK);
	if(!InteractionUsesControllers()) return(OK);
	done = TRUE;
	PadLightsResolve();
	if(NumberLightOutputs == 0) return(OK);
	FadersAnswered = FALSE;
	SendSysExToControllers(intro,sizeof(intro));
	for(t = 0; t < FADERSWAIT / 10 && !FadersAnswered; t++) {
		WaitABit(10L);
#if defined(__linux__)
		{ int k; for(k = 0; k < 20 && !FadersAnswered; k++) ListenToEvents(); } // Linux: events are read by the main thread
#endif
		}
	if(FadersAnswered) BPPrintMessage(0,odInfo,"👉 Positions of the faders read from the controller: %s\n",FadersText);
	else {
		// 2026-12-18 Said in all cases, as asked by the project owner: otherwise a failure looked like a success
		BPPrintMessage(0,odWarning,"👉 The positions of the faders could not be read: the controller did not answer within %.1f s. The faders will act when they move. Only the AKAI APC mini mk2 is known to answer.\n",FADERSWAIT / 1000.);
		InteractionReceived("Positions of the faders not received: the faders will act when they move",FALSE);
		}
	return(OK);
	}
