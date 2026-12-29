// DMX.c (BP3)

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

// Control of lights (DMX512) together with real-time MIDI, Csound, SuperCollider or OSC (2026-12-29) - by Claude

// The lights file (option "-li FILE", named by a line "-li.NAME" on top of a grammar or data) describes the lamps and the cues:
//
//    Fixture front = universe 0 channel 1: dimmer red green blue     channels 1 to 4 of universe 0 ("-" = channel not used)
//    Group stage = front back                                        "all" is the group of all fixtures
//    Start front pan 50                                              level before the first cue (0 otherwise)
//    Stop fade = 1 s                                                 fade to black at the end and on STOP (1 s if not set)
//    Cue sunrise
//    0% front red 100 green 20, back dimmer 0
//    100% front dimmer 100 green 80
//    Cue strobe repeat 200 ms
//    0 ms all dimmer 100
//    50 ms all dimmer 0
//
// A cue is a time-object: each sound-object instance (or simple terminal of the alphabet) with the name of a cue plays it, from its start
// to its end as calculated by the time-setting algorithm. The lines of a cue give levels (0 to 100 %) at dates that are a percentage of the
// duration of the object ("50%") or a fixed time after its start ("50 ms", "0.2 s"). A level changes linearly from one line to the next.
// Before the first line naming it, a channel moves from the level it had when the cue started. After the cue it keeps its last level.
// With "repeat", the lines are played again and again until the end of the object, percentages being those of the period.
// If two cues use the same channel at the same time, it follows the one that started last.

// Levels are sent by the Art-Net 4 protocol (Artistic Licence), i.e. ArtDmx packets over UDP to port 6454: option "--dmx HOST[:PORT]",
// HOST being an Art-Net interface, a program such as QLC+, or "osc_resources/stage.py" on this computer.
// DMX transmits states, not events: each packet contains all levels of a universe. A thread sends them every 25 ms
// (DMX512 allows at most 44 frames per second) while they change, otherwise every 900 ms, as recommended (800 to 1000 ms).
// Being a thread, it is not interrupted when the console computes the next item: fades go on.

// sACN (2026-12-29): "--dmx sacn" sends them by the other usual protocol, sACN (Streaming ACN, ANSI E1.31), to the multicast address of each
// universe (239.255.x.y, UDP port 5568), "--dmx sacn:HOST[:PORT]" to one receiver only. sACN has no universe 0: if the lights file has one,
// all universes are numbered from 1. After a change, the packet is sent 3 more times. At the end, 3 packets tell that the stream is over.

// Files (2026-12-29): when the performance is not in real time (MIDI file, Csound score, event list), or with --rt-dump:
//    --cuesout FILE     list of the cues with their dates: text with tabulations, for a spreadsheet
//    --dmxout FILE      all levels, every 25 ms when they change, as a show of the program "ola_recorder" (Open Lighting Architecture)
// The events are kept until the end (DMXClose()), then the levels are calculated as the thread does (DMXWriteShow()).
// Date 0 is that of the MIDI file (its first event, DMXFileOrigin()), of the Csound score or of the event list.

// Clock: MakeSound() gives the cues of an item, with their dates in the score, to DMXStartItem(). The main thread tells the clock time
// of date 0 to the sending thread (DMXPoll(), called by stop()): it changes after a pause, a wait or a hold, in real-time MIDI
// (initTime, TimeStopped) and in real-time Csound, SuperCollider and OSC (CsRTOrigin).
// PAUSE and waits hold the lights. STOP and the end of the performance fade them to black. PANIC turns them off at once.
// Only intensities are faded: the "dimmer" of a fixture, or all its parameters except pan and tilt if it has no dimmer.

// Faders and pads (2026-12-29): lines of an interaction file ("-in", see DMXControlLine()) give controllers and keys to the lights:
//    IN Light sides = controller #48 channel 1        level of a fixture, a group or "all": 0 = dark, 127 = as in the cues (the default)
//    IN Blackout = pad 56 channel 1 colour 5          turns the lights off, then on again ("IN Blackout sides = ..." for some of them)
//    IN Cue flash = pad 57 channel 1 colour 3 duration 500 ms    plays a cue at once, even during a pause (1 s if no duration is given)
// They act on intensities only, when the levels are sent, so the cues go on behind them. The MIDI thread only writes integers in
// Controls[] (DMXControllerInput(), DMXPadPressed()), read by the sending thread. Pads are lit by PadGroupsPoll() (PadGroups.c).

// Lighting desk (2026-12-29): a cue may also hold messages for a desk or a program having its own cues, sent when they are due:
//    0% osc /eos/cue/1/12/fire             OSC message with its arguments: 5 (integer), 0.5 (float), "Go+ Exec 402" (string), true, false
//    100% msc stop 12                      MIDI Show Control: go, stop, resume, load, go off, with a cue number, "list N", "path N",
//                                          fire N (macro 1 to 127), all off, restore, reset
//    MSC = device 5 format 1               receiver (0 to 126 or "all", the default) and type of equipment (1 = lighting, the default)
//    On end msc all off                    on "start", "pause", "continue", "end" (the end or STOP) or "panic" ("end" if there is no such line)
// OSC messages are sent by the thread to the address given by option "--cue-osc HOST:PORT". MIDI Show Control messages are SysEx messages: the
// thread puts them in a queue (MSCQueue[]) and the main thread, which is the one using MIDI, sends them to all MIDI outputs except those
// lighting pads (DMXFlushMSC(), called by DMXPoll()). If the performance is stopped, the messages at 100% of the cues being played
// are sent at once, since they usually release something. A file may describe messages only, without any lamp.

// Option "--rt-dump": cues and their levels are written to the file with their dates, nothing is sent.

// DMX512 has no detection of errors: it should never control anything dangerous.

#include "-BP3.h"
#include "-BP3decl.h"
#include <stdint.h>

#if defined(_WIN64)
	#include <winsock2.h>
	#include <ws2tcpip.h>
	typedef SOCKET DMXsocket;
	#define DMX_NOSOCKET INVALID_SOCKET
	#define DMXclosesocket closesocket
	static CRITICAL_SECTION DMXMutex;
	static HANDLE DMXThreadId;
	#define DMXLock() EnterCriticalSection(&DMXMutex)
	#define DMXUnlock() LeaveCriticalSection(&DMXMutex)
#else
	#include <sys/types.h>
	#include <sys/socket.h>
	#include <netinet/in.h>
	#include <arpa/inet.h>
	#include <unistd.h>
	#include <netdb.h>
	#include <time.h>
	#include <pthread.h>
	typedef int DMXsocket;
	#define DMX_NOSOCKET (-1)
	#define DMXclosesocket close
	static pthread_mutex_t DMXMutex = PTHREAD_MUTEX_INITIALIZER;
	static pthread_t DMXThreadId;
	#define DMXLock() pthread_mutex_lock(&DMXMutex)
	#define DMXUnlock() pthread_mutex_unlock(&DMXMutex)
#endif

#define DMX_PORT 6454			// UDP port of Art-Net
#define SACN_PORT 5568			// UDP port of sACN
#define SACN_SIZE 638			// size of a sACN packet with 512 channels
#define SACN_REPEAT 3			// packets repeated after a change, and packets ending the stream
#define DMX_CHANNELS 512
#define DMX_MAXUNIVERSES 32
#define DMX_MAXUNIVERSE 32767	// Art-Net Port-Address: 15 bits
#define DMX_NAME 64				// maximum size of a name
#define DMX_MAXWORDS 512		// maximum number of words in a line
#define DMX_PERIOD 25			// ms between two packets of a universe whose levels change
#define DMX_KEEPALIVE 900000L	// microseconds between two packets of a universe whose levels don't change
#define DMX_RELEASE 100000L		// microseconds, see DMXPoll()
#define DMX_MAXCONTROLS 96		// lines of the interaction file for the lights
#define DMX_CUEDURATION 1000.	// ms, cue played by a pad
#define DMX_MAXMESSAGES 32		// messages for a desk in a cue (bits of DMXEvent.done)
#define DMX_MESSAGESIZE 512		// bytes
#define MSC_QUEUESIZE 64
#define MSC_MAXDATA 72			// bytes of a MIDI Show Control message
#define DMX_MAXERRORS 10		// errors of the lights file displayed

typedef struct {
	char name[DMX_NAME];
	int universe;				// index in DMXUniverse[]
	int channel;				// first channel, from 0
	int nparams;
	char (*param)[DMX_NAME];
	} DMXFixture;

typedef struct {
	char name[DMX_NAME];
	int n, *fixture;
	} DMXGroup;

typedef struct {
	int relative;				// TRUE: t is a fraction of the duration, FALSE: milliseconds
	double t, level;			// level 0 to 100
	} DMXPoint;

typedef struct {
	int universe, channel;
	int fixture, param;
	int npoints;
	DMXPoint *point;
	} DMXTrack;

typedef struct {
	int relative;				// as in DMXPoint
	double t;
	int msc;					// TRUE: MIDI Show Control (command and data), FALSE: OSC (whole packet)
	int length;
	unsigned char data[DMX_MESSAGESIZE];
	char text[2 * DMX_NAME];	// as written in the file, for --rt-dump
	} DMXMessage;

typedef struct {
	char name[DMX_NAME];
	int nmessages;
	DMXMessage *message;
	double repeat;				// period (ms), 0 if none
	double last;				// date (ms) of the last line given in ms
	int ntracks;
	DMXTrack *track;
	} DMXCue;

typedef struct {
	double start, end;			// ms, dates in the score
	int cue, started;
	long item;					// number of the item, for the list of cues
	int live;					// started by a pad: its dates are clock times (ms), not dates of the score
	unsigned long id;
	uint32_t done;				// messages already sent, one bit each
	double *from;				// level of each track when the cue started
	} DMXEvent;

typedef struct {
	double date;				// ms
	char text[2 * DMX_NAME + 100];
	} DMXDumpLine;

typedef struct {
	int number;					// Art-Net universe
	double level[DMX_CHANNELS];	// 0 to 100
	char fade[DMX_CHANNELS];	// TRUE if the channel is an intensity
	double gain[DMX_CHANNELS];	// 0 to 1, set by the faders and blackouts (DMXSetGains())
	unsigned long owner[DMX_CHANNELS];	// id of the event controlling the channel
	unsigned char sent[DMX_CHANNELS];
	int size;					// number of channels sent
	unsigned char sequence;
	int again;					// sACN: number of times the last packet should be repeated
	UInt64 date;				// clock time of the last packet
	} DMXUniverseData;

typedef struct {
	int kind;					// DMX_FADER, DMX_BLACKOUT, DMX_CUEPAD
	int chan, number;			// MIDI channel 1..16, controller or key
	int colour;					// lighting the pad
	int n, *target;				// fixtures
	int cue;
	double duration;			// ms, cue
	char name[DMX_NAME];		// fixture, group, "all" or cue
	volatile int value;			// fader: 0..127, blackout: TRUE if on, cue: TRUE while it is playing
	volatile int request;		// number of times the pad of a cue was pressed (MIDI thread)
	int done;					// number of requests executed (sending thread)
	} DMXControl;

enum { DMX_FADER, DMX_BLACKOUT, DMX_CUEPAD };

volatile int DMXBlackout = FALSE;	// PANIC: no fade

static char DMXHost[256] = "";
static int DMXPortNumber = DMX_PORT;
static int DMXDelay = 0;			// ms, option --dmx-delay
static int SACN = FALSE;			// protocol sACN instead of Art-Net
static int SACNMulticast = FALSE;
static int SACNShift = 0;			// 1 if the lights file has a universe 0
static unsigned char SACNSender[16];	// CID: identifier of this computer
static const char *CuesFileName = NULL, *ShowFileName = NULL;	// options --cuesout and --dmxout
static int DMXFileOn = FALSE;		// these files will be written
static int FileOriginKnown = FALSE;
static double FileOrigin = 0.;		// ms, date in the score of the start of the MIDI file
static double FileEnd = 0.;			// ms, end of the last item
static int DMXOn = FALSE;			// the thread is running
static int DMXLoaded = FALSE;		// a lights file was loaded
static int DMXChecked = FALSE;

static DMXFixture *Fixtures = NULL;
static DMXGroup *Groups = NULL;
static DMXCue *Cues = NULL;
static DMXUniverseData *Universes = NULL;
static int NFixtures = 0, NGroups = 0, NCues = 0, NUniverses = 0;
static double StopFade = 1000.;		// ms

// Shared with the thread, protected by DMXMutex
static DMXEvent *Events = NULL;
static long NEvents = 0L, MaxEvents = 0L;
static unsigned long EventId = 0L;
static int64_t ClockOrigin = 0, HeldOrigin = 0;	// clock time (microseconds) of date 0 of the score
static int ClockKnown = FALSE, Held = FALSE, Closing = FALSE;
static UInt64 HeldRelease = 0;		// clock time at which the pause ended
static double LastDate = -1.e30;	// date (ms) reached by the lights
static int SendErrors = 0;

static DMXControl Controls[DMX_MAXCONTROLS];	// changed by DMXControlsApplied() only, with DMXMutex locked
static DMXControl NewControls[DMX_MAXCONTROLS];	// being read by DMXControlLine()
static volatile int NControls = 0;
static int NNewControls = 0;

static DMXsocket DMXSocket = DMX_NOSOCKET;
static struct sockaddr_in DMXAddress;

enum { ON_START, ON_PAUSE, ON_CONTINUE, ON_END, ON_PANIC, NTRANSPORTS };
static const char *TransportName[NTRANSPORTS] = {"start","pause","continue","end","panic"};
static DMXCue Transport[NTRANSPORTS];	// only their messages are used
static int NOSCMessages = 0, NMSCMessages = 0;
static unsigned char MSCDevice = 0x7F, MSCFormat = 0x01;	// all receivers, lighting
static char CueOSCHost[256] = "";	// option --cue-osc
static int CueOSCPort = 0;
static struct sockaddr_in CueOSCAddress;
static int SendLevels = FALSE, SendOSCCues = FALSE;
static unsigned char MSCQueue[MSC_QUEUESIZE][MSC_MAXDATA];	// protected by DMXMutex
static int MSCLength[MSC_QUEUESIZE], NMSCQueue = 0, MSCWarned = FALSE;

static DMXDumpLine *DumpLines = NULL;
static long NDump = 0L, MaxDump = 0L;


// ================== Lights file ==================

static int DMXSame(const char* a,const char* b) {
	// Names are compared without distinction of case
	while(*a != '\0' && tolower((unsigned char) *a) == tolower((unsigned char) *b)) { a++; b++; }
	return (*a == '\0' && *b == '\0');
	}

static void* DMXGrow(void* p,size_t n,size_t size) {
	// One more element at the end of a table of n elements. The table is unchanged if NULL is returned
	void *q = realloc(p,(n + 1) * size);
	if(q == NULL) {
		BPPrintMessage(0,odError,"=> Out of memory for the lights\n");
		return NULL;
		}
	memset((char*) q + n * size,0,size);
	return q;
	}

static int DMXNumber(const char* word,double* x) {
	char *end;
	*x = strtod(word,&end);
	return (end != word && *end == '\0' && isfinite(*x));
	}

static int DMXTime(char** word,int n,int* k,int* relative,double* t) {
	// Reads "50%", "50 %", "200 ms", "200ms", "0.2 s" from word *k. Fraction of the duration, or milliseconds
	char *end;
	const char *unit;
	if(*k >= n) return FALSE;
	*t = strtod(word[*k],&end);
	if(end == word[*k] || !isfinite(*t) || *t < 0.) return FALSE;
	unit = end;
	if(*unit == '\0') {
		if(*k + 1 >= n) return FALSE;
		unit = word[++(*k)];
		}
	(*k)++;
	*relative = FALSE;
	if(strcmp(unit,"%") == 0) {
		*relative = TRUE;
		*t /= 100.;
		return (*t <= 1.);
		}
	if(DMXSame(unit,"ms")) return TRUE;
	if(DMXSame(unit,"s")) {
		*t *= 1000.;
		return TRUE;
		}
	return FALSE;
	}

static int DMXUniverseIndex(int number) {
	int i;
	DMXUniverseData *p;
	for(i = 0; i < NUniverses; i++) if(Universes[i].number == number) return i;
	if(NUniverses >= DMX_MAXUNIVERSES) return -1;
	if((p = (DMXUniverseData*) DMXGrow(Universes,NUniverses,sizeof(DMXUniverseData))) == NULL) return -1;
	Universes = p;
	Universes[NUniverses].number = number;
	return NUniverses++;
	}

static int DMXFindFixture(const char* name) {
	int i;
	for(i = 0; i < NFixtures; i++) if(DMXSame(Fixtures[i].name,name)) return i;
	return -1;
	}

static int DMXFindGroup(const char* name) {
	int i;
	for(i = 0; i < NGroups; i++) if(DMXSame(Groups[i].name,name)) return i;
	return -1;
	}

static int DMXTargets(const char* name,int* target) {
	// Fixtures named by a fixture, a group or "all" (at most NFixtures): their number, 0 if the name is unknown
	int i, n;
	if((i = DMXFindFixture(name)) >= 0) {
		target[0] = i;
		return 1;
		}
	if((i = DMXFindGroup(name)) >= 0) {
		for(n = 0; n < Groups[i].n; n++) target[n] = Groups[i].fixture[n];
		return n;
		}
	if(DMXSame(name,"all")) {
		for(n = 0; n < NFixtures; n++) target[n] = n;
		return n;
		}
	return 0;
	}

static const char* DMXFixtureLine(char** word,int n) {
	// Fixture NAME universe U channel C param param...
	double u, c;
	int i, k, universe, dimmer;
	DMXFixture *p, *f;
	if(n < 7 || !DMXSame(word[2],"universe") || !DMXSame(word[4],"channel") || !DMXNumber(word[3],&u) || !DMXNumber(word[5],&c))
		return "expected: Fixture NAME = universe U channel C: PARAMETER PARAMETER...";
	if(u < 0. || u > DMX_MAXUNIVERSE || u != floor(u)) return "the universe should be a number from 0 to 32767";
	if(c < 1. || c != floor(c) || c - 1. + (n - 6) > DMX_CHANNELS) return "channels should be from 1 to 512";
	if(DMXFindFixture(word[1]) >= 0 || DMXFindGroup(word[1]) >= 0 || DMXSame(word[1],"all")) return "this name is already used";
	for(i = 6; i < n; i++) {
		double x;
		if(DMXNumber(word[i],&x) || strcmp(word[i],",") == 0) return "names of parameters are expected after the channel";
		for(k = 6; k < i; k++)
			if(strcmp(word[i],"-") != 0 && DMXSame(word[i],word[k])) return "the same parameter is named twice";
		}
	if((universe = DMXUniverseIndex((int) u)) < 0) return "too many universes";
	if((p = (DMXFixture*) DMXGrow(Fixtures,NFixtures,sizeof(DMXFixture))) == NULL) return "out of memory";
	Fixtures = p;
	f = &Fixtures[NFixtures];
	strcpy(f->name,word[1]);
	f->universe = universe;
	f->channel = (int) c - 1;
	f->nparams = n - 6;
	if((f->param = malloc((size_t) f->nparams * DMX_NAME)) == NULL) return "out of memory";
	dimmer = FALSE;
	for(i = 0; i < f->nparams; i++) {
		strcpy(f->param[i],word[6 + i]);
		if(DMXSame(f->param[i],"dimmer")) dimmer = TRUE;
		}
	for(i = 0; i < f->nparams; i++) {
		// Intensities, faded at the end
		char *name = f->param[i];
		char start[5];
		snprintf(start,sizeof(start),"%.4s",name);
		k = DMXSame(start,"tilt");
		start[3] = '\0';
		if(DMXSame(start,"pan")) k = TRUE;
		Universes[universe].fade[f->channel + i] = dimmer ? DMXSame(name,"dimmer") : (!k && strcmp(name,"-") != 0);
		}
	if(f->channel + f->nparams > Universes[universe].size) Universes[universe].size = f->channel + f->nparams;
	NFixtures++;
	return NULL;
	}

static const char* DMXGroupLine(char** word,int n,int* target) {
	// Group NAME fixture fixture...
	DMXGroup *p, *g;
	int i, j, k, m;
	if(n < 3) return "expected: Group NAME = FIXTURE FIXTURE...";
	if(DMXFindFixture(word[1]) >= 0 || DMXFindGroup(word[1]) >= 0 || DMXSame(word[1],"all")) return "this name is already used";
	if((p = (DMXGroup*) DMXGrow(Groups,NGroups,sizeof(DMXGroup))) == NULL) return "out of memory";
	Groups = p;
	g = &Groups[NGroups];
	if((g->fixture = (int*) malloc((size_t)(NFixtures + 1) * sizeof(int))) == NULL) return "out of memory";
	g->n = 0;
	for(i = 2; i < n; i++) {
		if(strcmp(word[i],",") == 0) continue;
		if((m = DMXTargets(word[i],target)) == 0) {
			free(g->fixture);
			return "a name is neither a fixture nor a group defined above";
			}
		for(j = 0; j < m; j++) {
			for(k = 0; k < g->n; k++) if(g->fixture[k] == target[j]) break;
			if(k == g->n) g->fixture[g->n++] = target[j];
			}
		}
	strcpy(g->name,word[1]);
	NGroups++;
	return NULL;
	}

static int DMXAddPoint(DMXCue* cue,int fixture,int param,int relative,double t,double level) {
	int i;
	DMXTrack *track;
	DMXPoint *point;
	for(i = 0; i < cue->ntracks; i++)
		if(cue->track[i].fixture == fixture && cue->track[i].param == param) break;
	if(i == cue->ntracks) {
		if((track = (DMXTrack*) DMXGrow(cue->track,cue->ntracks,sizeof(DMXTrack))) == NULL) return MISSED;
		cue->track = track;
		track[i].fixture = fixture;
		track[i].param = param;
		track[i].universe = Fixtures[fixture].universe;
		track[i].channel = Fixtures[fixture].channel + param;
		cue->ntracks++;
		}
	track = &(cue->track[i]);
	if((point = (DMXPoint*) DMXGrow(track->point,track->npoints,sizeof(DMXPoint))) == NULL) return MISSED;
	track->point = point;
	point[track->npoints].relative = relative;
	point[track->npoints].t = t;
	point[track->npoints].level = level;
	track->npoints++;
	return OK;
	}

static const char* DMXLevels(char** word,int n,int k,int* target,DMXCue* cue,int relative,double t) {
	// TARGET param level param level..., TARGET param level... from word k, for a cue, or for the starting levels if cue is NULL
	int i, j, m, found;
	double level;
	DMXFixture *f;
	if(k >= n) return "expected: names of lights, parameters and levels";
	while(k < n) {
		if((m = DMXTargets(word[k],target)) == 0) return "a name is neither a fixture nor a group";
		k++;
		if(k >= n || strcmp(word[k],",") == 0) return "a parameter and its level are expected after the name of a light";
		while(k < n && strcmp(word[k],",") != 0) {
			if(k + 1 >= n || !DMXNumber(word[k + 1],&level) || level < 0. || level > 100.) return "each parameter should be followed by a level from 0 to 100";
			found = FALSE;
			for(i = 0; i < m; i++) { // The fixtures of a group that don't have this parameter ignore it
				f = &Fixtures[target[i]];
				for(j = 0; j < f->nparams; j++) {
					if(strcmp(word[k],"-") == 0 || !DMXSame(f->param[j],word[k])) continue;
					found = TRUE;
					if(cue == NULL) Universes[f->universe].level[f->channel + j] = level;
					else if(DMXAddPoint(cue,target[i],j,relative,t,level) != OK) return "out of memory";
					}
				}
			if(!found) return "unknown parameter of this light";
			k += 2;
			}
		if(k < n) k++; // The comma
		}
	return NULL;
	}

// ------ Messages for a lighting desk

static int DMXNextWord(const char** p,char* word,size_t size) {
	// Next word of a line, "=" and ":" being ignored as in DMXWords(). FALSE if there is none or it is too long
	size_t k = 0;
	while(isspace((unsigned char) **p) || **p == '=' || **p == ':') (*p)++;
	while(**p != '\0' && !isspace((unsigned char) **p) && **p != '=' && **p != ':') {
		if(k + 1 >= size) return FALSE;
		word[k++] = *(*p)++;
		}
	word[k] = '\0';
	return (k > 0);
	}

static int DMXIsMessage(const char* word) {
	return (DMXSame(word,"osc") || DMXSame(word,"msc"));
	}

static int OSCAddString(unsigned char* data,int size,int* n,const char* text) {
	// Zero-terminated, then padded to a multiple of 4 bytes
	int length = (int) strlen(text), padded = (length / 4 + 1) * 4;
	if(*n + padded > size) return FALSE;
	memset(&data[*n],0,(size_t) padded);
	memcpy(&data[*n],text,(size_t) length);
	*n += padded;
	return TRUE;
	}

static const char* DMXParseOSC(const char* p,DMXMessage* m) {
	// ADDRESS argument argument...
	char word[DMX_MESSAGESIZE], types[34];
	unsigned char data[DMX_MESSAGESIZE];
	int n = 0, ntypes = 1, k, quoted, i;
	uint32_t bits;
	long integer;
	double x;
	float f;
	char *end;
	const char *toolong = "this OSC message is too long";
	while(isspace((unsigned char) *p)) p++;
	for(k = 0; *p != '\0' && !isspace((unsigned char) *p); p++) {
		if((unsigned char) *p < 33 || (unsigned char) *p > 126 || strchr("#*,?[]{}",*p) != NULL) return "an OSC address can't contain # * , ? [ ] { } or accents";
		if(k + 1 >= (int) sizeof(word)) return toolong;
		word[k++] = *p;
		}
	word[k] = '\0';
	if(k < 2 || word[0] != '/') return "an OSC message starts with its address, e.g. osc /eos/cue/12/fire";
	m->length = 0;
	if(!OSCAddString(m->data,DMX_MESSAGESIZE,&(m->length),word)) return toolong;
	types[0] = ',';
	while(TRUE) {
		while(isspace((unsigned char) *p)) p++;
		if(*p == '\0') break;
		if(ntypes >= 32) return "too many arguments";
		quoted = (*p == '"');
		if(quoted) p++;
		for(k = 0; *p != '\0' && (quoted ? (*p != '"') : !isspace((unsigned char) *p)); p++) {
			if(k + 1 >= (int) sizeof(word)) return toolong;
			word[k++] = *p;
			}
		word[k] = '\0';
		if(quoted) {
			if(*p != '"') return "the quotation mark is not closed";
			p++;
			if(*p != '\0' && !isspace((unsigned char) *p)) return "a space is expected after the quotation mark";
			}
		if(!quoted && (DMXSame(word,"true") || DMXSame(word,"false"))) {
			types[ntypes++] = DMXSame(word,"true") ? 'T' : 'F';
			continue;
			}
		if(!quoted && DMXNumber(word,&x)) {
			integer = strtol(word,&end,10);
			if(*end == '\0' && fabs(x) <= 2147483647.) {
				types[ntypes++] = 'i';
				bits = (uint32_t)(int32_t) integer;
				}
			else {
				types[ntypes++] = 'f';
				f = (float) x;
				memcpy(&bits,&f,4);
				}
			if(n + 4 > (int) sizeof(data)) return toolong;
			for(i = 3; i >= 0; i--) data[n++] = (unsigned char)((bits >> (8 * i)) & 0xFF);
			continue;
			}
		types[ntypes++] = 's';
		if(!OSCAddString(data,sizeof(data),&n,word)) return toolong;
		}
	types[ntypes] = '\0';
	if(!OSCAddString(m->data,DMX_MESSAGESIZE,&(m->length),types) || m->length + n > DMX_MESSAGESIZE) return toolong;
	memcpy(&(m->data[m->length]),data,(size_t) n);
	m->length += n;
	return NULL;
	}

static int MSCAddNumber(DMXMessage* m,const char* word) {
	// Number of a cue, a list or a path: digits and points, sent as text
	size_t length = strlen(word);
	if(length == 0 || length > 16 || !isdigit((unsigned char) word[0]) || strspn(word,"0123456789.") != length) return FALSE;
	memcpy(&(m->data[m->length]),word,length);
	m->length += (int) length;
	return TRUE;
	}

static const char* DMXParseMSC(const char* p,DMXMessage* m) {
	// go 12 list 1 path 1, stop 12, resume 12, load 12, go off 12, fire 5, all off, restore, reset. Commands 1 to 11 of MIDI Show Control
	char word[DMX_NAME];
	const char *expected = "expected: msc go, stop, resume, load, go off (with a cue number, then list N), fire N, all off, restore or reset";
	const char *badnumber = "the number of a cue or list has digits and points only, e.g. 12.5";
	int command, i, more;
	double x;
	static const struct { const char *name; int command; } Command[] =
		{{"go",1},{"stop",2},{"resume",3},{"load",5},{"fire",7},{"alloff",8},{"all",8},{"restore",9},{"reset",10},{"gooff",11}};
	if(!DMXNextWord(&p,word,sizeof(word))) return expected;
	command = 0;
	for(i = 0; i < (int)(sizeof(Command) / sizeof(Command[0])); i++) if(DMXSame(word,Command[i].name)) command = Command[i].command;
	if(command == 0) return expected;
	i = DMXSame(word,"all");
	more = DMXNextWord(&p,word,sizeof(word));
	if(i && (!more || !DMXSame(word,"off"))) return expected;
	if(i || (command == 1 && more && DMXSame(word,"off"))) {
		if(!i) command = 11;
		more = DMXNextWord(&p,word,sizeof(word));
		}
	m->data[0] = (unsigned char) command;
	m->length = 1;
	if(command == 7) {
		if(!more || !DMXNumber(word,&x) || x < 1. || x > 127. || x != floor(x)) return "expected: msc fire N, N being a macro from 1 to 127";
		m->data[m->length++] = (unsigned char) x;
		more = DMXNextWord(&p,word,sizeof(word));
		}
	else if(more && command != 8 && command != 9 && command != 10) {
		if(!MSCAddNumber(m,word)) return badnumber;
		more = DMXNextWord(&p,word,sizeof(word));
		for(i = 0; more && i < 2; i++) {
			if(!DMXSame(word,(i == 0) ? "list" : "path")) break;
			m->data[m->length++] = 0;
			if(!DMXNextWord(&p,word,sizeof(word)) || !MSCAddNumber(m,word)) return badnumber;
			more = DMXNextWord(&p,word,sizeof(word));
			}
		}
	else if(command == 5) return "msc load should be followed by the number of a cue";
	if(more || *p != '\0') return expected;
	return NULL;
	}

static int DMXMessageLine(const char* line,DMXCue* cue,double* last,const char** error) {
	// "DATE osc ...", "DATE msc ...", "On EVENT osc ...", "On EVENT msc ...". FALSE if the line is something else
	char buffer[3][DMX_NAME], *word[3];
	const char *p = line;
	int n, i, k, relative = FALSE;
	double t = 0.;
	DMXCue *target;
	DMXMessage *message, *m;
	for(n = 0; n < 3; n++) {
		word[n] = buffer[n];
		if(!DMXNextWord(&p,buffer[n],DMX_NAME)) return FALSE;
		if(n > 0 && DMXIsMessage(word[n])) break;
		}
	if(n == 3) return FALSE;
	if(DMXSame(word[0],"on")) {
		target = NULL;
		if(n == 2) for(i = 0; i < NTRANSPORTS; i++) if(DMXSame(word[1],TransportName[i]) || (i == ON_END && DMXSame(word[1],"stop"))) target = &Transport[i];
		if(target == NULL) {
			*error = "expected: On start, On pause, On continue, On end or On panic, then osc or msc";
			return TRUE;
			}
		}
	else if(isdigit((unsigned char) word[0][0]) || word[0][0] == '.') {
		target = cue;
		k = 0;
		if(cue == NULL) *error = "this line does not belong to a cue";
		else if(!DMXTime(word,n,&k,&relative,&t) || k != n) *error = "a date should be a percentage (0% to 100%) or a time in ms or s";
		else if(cue->repeat > 0.) *error = "a cue with « repeat » can't hold messages";
		else if(t < last[relative]) *error = "the lines of a cue should be in the order of their dates";
		if(*error != NULL) return TRUE;
		}
	else return FALSE;
	if(target->nmessages >= DMX_MAXMESSAGES) {
		*error = "too many messages";
		return TRUE;
		}
	if((message = (DMXMessage*) DMXGrow(target->message,target->nmessages,sizeof(DMXMessage))) == NULL) {
		*error = "out of memory";
		return TRUE;
		}
	target->message = message;
	m = &message[target->nmessages];
	m->msc = DMXSame(word[n],"msc");
	if((*error = m->msc ? DMXParseMSC(p,m) : DMXParseOSC(p,m)) != NULL) return TRUE;
	m->relative = relative;
	m->t = t;
	snprintf(m->text,sizeof(m->text),"%s%.*s",m->msc ? "msc" : "osc",(int) sizeof(m->text) - 8,p);
	target->nmessages++;
	if(m->msc) NMSCMessages++;
	else NOSCMessages++;
	if(target == cue) {
		last[relative] = t;
		if(!relative) cue->last = t;
		}
	return TRUE;
	}

static const char* MSCLine(char** word,int n) {
	// MSC device 5 format 1
	int i;
	double x;
	if(n < 3 || n % 2 == 0) return "expected: MSC = device N format N";
	for(i = 1; i < n; i += 2) {
		if(DMXSame(word[i],"device") && DMXSame(word[i + 1],"all")) MSCDevice = 0x7F;
		else if(!DMXNumber(word[i + 1],&x) || x < 0. || x > 127. || x != floor(x)) return "a number from 0 to 127 is expected";
		else if(DMXSame(word[i],"device")) MSCDevice = (unsigned char) x;
		else if(DMXSame(word[i],"format") && x >= 1.) MSCFormat = (unsigned char) x;
		else return "expected: MSC = device N format N";
		}
	return NULL;
	}

static int DMXWords(char* line,char** word,char* buffer,size_t size) {
	// Words of a line, "=" and ":" being ignored and "," being a word: their number, or -1 if the line is too long
	int n = 0;
	size_t k = 0;
	char *p = line;
	while(*p != '\0') {
		if(isspace((unsigned char) *p) || *p == '=' || *p == ':') { p++; continue; }
		if(n >= DMX_MAXWORDS || k + 2 >= size) return -1;
		word[n++] = &buffer[k];
		if(*p == ',') buffer[k++] = *p++;
		else while(*p != '\0' && !isspace((unsigned char) *p) && *p != '=' && *p != ':' && *p != ',') {
			if(k + 2 >= size || &buffer[k] - word[n - 1] >= DMX_NAME - 1) return -1;
			buffer[k++] = *p++;
			}
		buffer[k++] = '\0';
		}
	return n;
	}

int DMXLoadFile(const char* path) {
	// Option "-li FILE". An incorrect line is reported and ignored
	FILE *ptr;
	char line[4096], copy[4096], buffer[8192], *word[DMX_MAXWORDS], *p;
	const char *error;
	int n, k, number, errors, relative, *target, tsize;
	double t, last[2];
	DMXCue *cue, *newcues;
	if((ptr = my_fopen(1,path,"r")) == NULL) {
		BPPrintMessage(0,odError,"=> Could not open the lights file: %s\n",path);
		return MISSED;
		}
	BPPrintMessage(0,odInfo,"Reading lights: %s\n",path);
	cue = NULL;
	target = NULL; tsize = 0;
	number = errors = 0;
	last[0] = last[1] = 0.;
	while(fgets(line,sizeof(line),ptr) != NULL) {
		number++;
		if(number == 1 && strncmp(line,"\xEF\xBB\xBF",3) == 0) memmove(line,line + 3,strlen(line + 3) + 1);
		for(p = line, k = FALSE; *p != '\0'; p++) { // A comment starts with "//", unless it is between quotation marks
			if(*p == '"') k = !k;
			else if(!k && p[0] == '/' && p[1] == '/') { *p = '\0'; break; }
			}
		n = (int) strlen(line);
		while(n > 0 && isspace((unsigned char) line[n - 1])) line[--n] = '\0';
		if(n == 0) continue;
		strcpy(copy,line);
		if(NFixtures + 1 > tsize) {
			int *q = (int*) realloc(target,(size_t)(NFixtures + 1) * sizeof(int));
			if(q == NULL) break;
			target = q;
			tsize = NFixtures + 1;
			}
		error = NULL;
		if(n < (int) sizeof(line) - 1 && DMXMessageLine(line,cue,last,&error)) { // 2026-12-29 Message for a desk
			if(DMXSame(strtok(line," \t"),"on")) cue = NULL;
			}
		else if(n >= (int) sizeof(line) - 1 || (n = DMXWords(line,word,buffer,sizeof(buffer))) < 0) error = "the line or a name is too long";
		else if(n == 0) continue;
		else if(DMXSame(word[0],"MSC")) { cue = NULL; error = MSCLine(word,n); }
		else if(DMXSame(word[0],"Fixture")) { cue = NULL; error = DMXFixtureLine(word,n); }
		else if(DMXSame(word[0],"Group")) { cue = NULL; error = DMXGroupLine(word,n,target); }
		else if(DMXSame(word[0],"Start")) { cue = NULL; error = DMXLevels(word,n,1,target,NULL,FALSE,0.); }
		else if(DMXSame(word[0],"Stop")) {
			cue = NULL;
			k = 2;
			if(n < 3 || !DMXSame(word[1],"fade") || !DMXTime(word,n,&k,&relative,&t) || relative || k != n || t > 60000.) error = "expected: Stop fade = N s (at most 60 s)";
			else StopFade = t;
			}
		else if(DMXSame(word[0],"Cue")) {
			cue = NULL;
			t = 0.;
			k = 3;
			if(n < 2) error = "expected: Cue NAME, or Cue NAME repeat N ms";
			else if(n > 2 && (!DMXSame(word[2],"repeat") || !DMXTime(word,n,&k,&relative,&t) || relative || k != n || t < 2. * DMX_PERIOD))
				error = "expected: Cue NAME repeat N ms (at least 50 ms)";
			for(k = 0; error == NULL && k < NCues; k++)
				if(strcmp(Cues[k].name,word[1]) == 0) error = "this cue is already defined";
			if(error == NULL && (newcues = (DMXCue*) DMXGrow(Cues,NCues,sizeof(DMXCue))) != NULL) {
				Cues = newcues;
				cue = &Cues[NCues++];
				strcpy(cue->name,word[1]); // As in the alphabet: upper and lower case are different
				cue->repeat = t;
				last[0] = last[1] = 0.;
				}
			}
		else if(isdigit((unsigned char) word[0][0]) || word[0][0] == '.') {
			k = 0;
			if(cue == NULL) error = "this line does not belong to a cue";
			else if(!DMXTime(word,n,&k,&relative,&t)) error = "a date should be a percentage (0% to 100%) or a time in ms or s";
			else if(t < last[relative]) error = "the lines of a cue should be in the order of their dates";
			else if(cue->repeat > 0. && !relative && t > cue->repeat) error = "this date is after the end of the period";
			else error = DMXLevels(word,n,k,target,cue,relative,t);
			if(error == NULL) {
				last[relative] = t;
				if(!relative) cue->last = t;
				}
			}
		else error = "expected: Fixture, Group, Start, Stop fade, Cue, MSC, On, or a date in a cue";
		if(error != NULL && ++errors <= DMX_MAXERRORS)
			BPPrintMessage(0,odError,"=> Lights file, line %d ignored: %s\n   %s\n",number,error,copy);
		}
	my_fclose(ptr);
	free(target);
	if(errors > DMX_MAXERRORS) BPPrintMessage(0,odError,"=> Lights file: %d incorrect lines in all\n",errors);
	if(NOSCMessages + NMSCMessages == 0) BPPrintMessage(0,odInfo,"👉 Lights: %d fixture(s) and %d cue(s)\n",NFixtures,NCues);
	else BPPrintMessage(0,odInfo,"👉 Lights: %d fixture(s), %d cue(s), %d OSC and %d MIDI Show Control message(s) for a desk\n",NFixtures,NCues,NOSCMessages,NMSCMessages);
	DMXLoaded = (NFixtures > 0 || NOSCMessages + NMSCMessages > 0);
	return OK;
	}


// ================== Levels ==================

static double DMXValue(DMXCue* cue,DMXTrack* track,double from,double tau,double duration) {
	// Level of a channel 'tau' ms after the start of a cue lasting 'duration' ms
	int i;
	double t, t0, v0, d;
	d = duration;
	if(cue->repeat > 0.) {
		if(tau >= duration) return track->point[track->npoints - 1].level;
		d = cue->repeat;
		if(tau >= d) {
			from = track->point[track->npoints - 1].level;
			tau = fmod(tau,d);
			}
		}
	t0 = 0.;
	v0 = from;
	for(i = 0; i < track->npoints; i++) {
		t = track->point[i].relative ? track->point[i].t * d : track->point[i].t;
		if(t < t0) t = t0; // "%" and "ms" in the same cue, for a short object
		if(tau < t) return v0 + (track->point[i].level - v0) * (tau - t0) / (t - t0);
		t0 = t;
		v0 = track->point[i].level;
		}
	return v0;
	}

static double DMXEventEnd(DMXEvent* e) {
	// Lines dated in ms are played to the last one, even if the object is shorter (e.g. the decay of a flash)
	double end = e->end;
	if(Cues[e->cue].repeat <= 0. && e->start + Cues[e->cue].last > end) end = e->start + Cues[e->cue].last;
	return end;
	}

static void DMXEvaluate(double date,double live) {
	// Levels at 'date' (score) and 'live' (clock), controlled by the cues started
	long i;
	int k;
	DMXCue *cue;
	DMXTrack *track;
	DMXUniverseData *u;
	for(i = 0; i < NEvents && Events[i].started; i++) {
		cue = &Cues[Events[i].cue];
		for(k = 0; k < cue->ntracks; k++) {
			track = &(cue->track[k]);
			u = &Universes[track->universe];
			if(u->owner[track->channel] != Events[i].id) continue; // Another cue started later on this channel
			u->level[track->channel] = DMXValue(cue,track,Events[i].from[k],(Events[i].live ? live : date) - Events[i].start,Events[i].end - Events[i].start);
			}
		}
	return;
	}

static void DMXStartEvent(DMXEvent* e) {
	// The cue takes the control of its channels, the levels being those at its start
	int k;
	DMXCue *cue = &Cues[e->cue];
	DMXUniverseData *u;
	for(k = 0; k < cue->ntracks; k++) {
		u = &Universes[cue->track[k].universe];
		e->from[k] = u->level[cue->track[k].channel];
		u->owner[cue->track[k].channel] = e->id;
		}
	e->started = TRUE;
	return;
	}

static int DMXMoreEvents(void) {
	// Room for one more event, DMXMutex being locked
	DMXEvent *p;
	if(NEvents < MaxEvents) return TRUE;
	if((p = (DMXEvent*) realloc(Events,(size_t)(MaxEvents + 256L) * sizeof(DMXEvent))) == NULL) return FALSE;
	Events = p;
	MaxEvents += 256L;
	return TRUE;
	}

static void DMXSendMessage(DMXMessage* m) {
	// Called with DMXMutex locked. OSC messages are sent now, MIDI Show Control messages by DMXFlushMSC()
	unsigned char *q;
	if(!m->msc) {
		if(SendOSCCues && sendto(DMXSocket,(const char*) m->data,m->length,0,(struct sockaddr*) &CueOSCAddress,sizeof(CueOSCAddress)) < 0) SendErrors++;
		return;
		}
	if(NMSCQueue >= MSC_QUEUESIZE || m->length + 6 > MSC_MAXDATA) return;
	q = MSCQueue[NMSCQueue];
	q[0] = 0xF0; q[1] = 0x7F;
	q[2] = MSCDevice;
	q[3] = 0x02;
	q[4] = MSCFormat;
	memcpy(&q[5],m->data,(size_t) m->length);
	q[5 + m->length] = 0xF7;
	MSCLength[NMSCQueue++] = m->length + 6;
	return;
	}

static void DMXEventMessages(DMXEvent* e,double tau,int release) {
	// Messages of a cue that are due 'tau' ms after its start. 'release': the cue is interrupted, only those at 100% are sent
	int i;
	DMXMessage *m;
	DMXCue *cue = &Cues[e->cue];
	if(!DMXOn) return; // Files
	for(i = 0; i < cue->nmessages; i++) {
		m = &(cue->message[i]);
		if(e->done & ((uint32_t) 1 << i)) continue;
		if(release ? !(m->relative && m->t >= 1.) : (m->relative ? m->t * (e->end - e->start) : m->t) > tau) continue;
		DMXSendMessage(m);
		e->done |= (uint32_t) 1 << i;
		}
	return;
	}

static void DMXReleaseEvents(void) {
	long i;
	for(i = 0; i < NEvents && Events[i].started; i++) DMXEventMessages(&Events[i],0.,TRUE);
	return;
	}

static void DMXTransport(int event) {
	int i;
	for(i = 0; i < Transport[event].nmessages; i++) DMXSendMessage(&(Transport[event].message[i]));
	return;
	}

static void DMXPlayPads(double date,double live) {
	// Called by the thread, DMXMutex being locked: start the cues whose pads have been pressed
	long i, j;
	int c;
	DMXEvent e;
	for(c = 0; c < NControls; c++) {
		if(Controls[c].kind != DMX_CUEPAD || Controls[c].done == Controls[c].request) continue;
		Controls[c].done = Controls[c].request;
		if(Cues[Controls[c].cue].ntracks + Cues[Controls[c].cue].nmessages == 0) continue;
		if(!DMXMoreEvents() || (e.from = (double*) calloc((size_t) Cues[Controls[c].cue].ntracks + 1,sizeof(double))) == NULL) continue;
		DMXEvaluate(date,live);
		e.start = live;
		e.end = live + Controls[c].duration;
		e.cue = Controls[c].cue;
		e.live = TRUE;
		e.item = 0L;
		e.done = 0;
		e.id = ++EventId;
		DMXStartEvent(&e);
		for(i = 0; i < NEvents && Events[i].started; i++); // The cues started come first
		for(j = NEvents; j > i; j--) Events[j] = Events[j - 1];
		Events[i] = e;
		NEvents++;
		}
	return;
	}

static void DMXAdvance(int known,double date,double live) {
	// Called by the thread, DMXMutex being locked: start the cues due at 'date', set the levels and forget the cues that are over.
	// The cues of the score don't move if the date is not 'known' (pause, wait), those of the pads do
	long i, j;
	int c;
	if(date < LastDate) known = FALSE; // The clock was set back
	if(known) LastDate = date;
	else date = LastDate;
	for(i = 0; known && i < NEvents; i++) { // Sorted by date: the cues started come first
		if(Events[i].started) continue;
		if(Events[i].start > date) break;
		DMXEvaluate(Events[i].start,live);
		DMXStartEvent(&Events[i]);
		}
	DMXPlayPads(date,live);
	DMXEvaluate(date,live);
	for(i = 0; i < NEvents && Events[i].started; i++) DMXEventMessages(&Events[i],(Events[i].live ? live : date) - Events[i].start,FALSE);
	for(i = j = 0; i < NEvents; i++) {
		if(Events[i].started && DMXEventEnd(&Events[i]) <= (Events[i].live ? live : date)) free(Events[i].from);
		else Events[j++] = Events[i];
		}
	NEvents = j;
	for(c = 0; c < NControls; c++) {
		if(Controls[c].kind != DMX_CUEPAD) continue;
		for(i = 0; i < NEvents; i++) if(Events[i].live && Events[i].cue == Controls[c].cue) break;
		Controls[c].value = (i < NEvents);
		}
	return;
	}

static void DMXSetGains(void) {
	// Called by the thread, DMXMutex being locked: effect of the faders and blackouts on the intensities of each fixture
	int c, i, k;
	double gain;
	DMXFixture *f;
	for(i = 0; i < NUniverses; i++) for(k = 0; k < Universes[i].size; k++) Universes[i].gain[k] = 1.;
	for(c = 0; c < NControls; c++) {
		if(Controls[c].kind == DMX_FADER) gain = Controls[c].value / 127.;
		else if(Controls[c].kind == DMX_BLACKOUT) gain = Controls[c].value ? 0. : 1.;
		else continue;
		if(gain >= 1.) continue;
		for(i = 0; i < Controls[c].n; i++) {
			f = &Fixtures[Controls[c].target[i]];
			for(k = 0; k < f->nparams; k++)
				if(Universes[f->universe].fade[f->channel + k]) Universes[f->universe].gain[f->channel + k] *= gain;
			}
		}
	return;
	}


// ================== Faders and pads (interaction file) ==================

int DMXControlLine(char*** p_keyon,const char* line,int verbose) {
	// Line of an interaction file for the lights, called by ApplyInteraction() (Interaction.c).
	// Returns MISSED if it is not one, OK if it is set, ABORT if it is incorrect (reported)
	char text[MAXLIN], *word[24], *p;
	int i, k, n, kind, relative;
	double x;
	DMXControl c;
	const char *example, *owner;
	snprintf(text,sizeof(text),"%s",line);
	for(p = text; *p != '\0'; p++) if(*p == '=' || *p == '#' || *p == ',') *p = ' ';
	n = 0;
	for(p = strtok(text," \t\r\n"); p != NULL && n < 24; p = strtok(NULL," \t\r\n")) word[n++] = p;
	k = (n > 0 && DMXSame(word[0],"in")) ? 1 : 0;
	if(k >= n) return MISSED;
	if(DMXSame(word[k],"light") || DMXSame(word[k],"lights")) kind = DMX_FADER;
	else if(DMXSame(word[k],"blackout")) kind = DMX_BLACKOUT;
	else if(DMXSame(word[k],"cue")) kind = DMX_CUEPAD;
	else return MISSED;
	k++;
	if(kind == DMX_FADER) example = "IN Light all = controller #48 channel 1";
	else if(kind == DMX_BLACKOUT) example = "IN Blackout = pad 56 channel 1 colour 5";
	else example = "IN Cue flash = pad 57 channel 1 colour 3 duration 500 ms";
	if(!DMXLoaded) {
		if(gOptions.action == compile) return OK; // The lights file is not read
		if(verbose) InteractionProblem("« %s » ignored: the project names no lights file, or it describes no fixture (line « -li.NAME » on top)",line);
		return ABORT;
		}
	memset(&c,0,sizeof(c));
	c.kind = kind;
	c.duration = DMX_CUEDURATION;
	c.colour = (kind == DMX_BLACKOUT) ? 5 : 3;
	c.cue = -1;
	// Name of the lamps or of the cue. Without a name, all lamps
	strcpy(c.name,"all");
	if(k < n && (kind == DMX_CUEPAD || !(DMXSame(word[k],(kind == DMX_FADER) ? "controller" : "pad") || (kind == DMX_BLACKOUT && DMXSame(word[k],"key")))))
		snprintf(c.name,sizeof(c.name),"%s",word[k++]);
	if(kind == DMX_CUEPAD) {
		for(i = 0; i < NCues; i++) if(strcmp(Cues[i].name,c.name) == 0) c.cue = i;
		if(c.cue < 0) {
			if(verbose) InteractionProblem("« %s » ignored: the lights file has no cue named « %s »",line,c.name);
			return ABORT;
			}
		}
	// Controller or pad, and channel
	if(k >= n || !((kind == DMX_FADER) ? DMXSame(word[k],"controller") : (DMXSame(word[k],"pad") || DMXSame(word[k],"key")))) goto ERR;
	k++;
	if(k >= n || !DMXNumber(word[k],&x) || x < 0. || x > 127. || x != floor(x)) goto ERR;
	c.number = (int) x;
	k++;
	if(k + 1 >= n || !DMXSame(word[k],"channel") || !DMXNumber(word[k + 1],&x) || x < 1. || x > MAXCHAN || x != floor(x)) goto ERR;
	c.chan = (int) x;
	k += 2;
	while(k < n) {
		if(kind != DMX_FADER && k + 1 < n && (DMXSame(word[k],"colour") || DMXSame(word[k],"color"))) {
			if(!DMXNumber(word[k + 1],&x) || x < 0. || x > 127. || x != floor(x)) {
				if(verbose) InteractionProblem("« %s » ignored: the colour is a number from 0 to 127, or a name defined by the glossary of the project (e.g. « Green » in -gl.AKAI_APCmini)",line);
				return ABORT;
				}
			c.colour = (int) x;
			k += 2;
			}
		else if(kind == DMX_CUEPAD && DMXSame(word[k],"duration")) {
			k++;
			if(!DMXTime(word,n,&k,&relative,&(c.duration)) || relative || c.duration <= 0. || c.duration > 3600000.) {
				if(verbose) InteractionProblem("« %s » ignored: the duration should be e.g. 500 ms or 2 s, at most an hour",line);
				return ABORT;
				}
			}
		else goto ERR;
		}
	if(NNewControls >= DMX_MAXCONTROLS) {
		if(verbose) InteractionProblem("« %s » ignored: more than %d lines for the lights",line,DMX_MAXCONTROLS);
		return ABORT;
		}
	for(i = 0; kind != DMX_CUEPAD && i < NNewControls; i++) if(NewControls[i].kind == kind && DMXSame(NewControls[i].name,c.name)) {
		if(verbose) InteractionProblem("« %s » ignored: « %s » is already controlled by %s %d channel %d",line,c.name,(kind == DMX_FADER) ? "controller" : "pad",NewControls[i].number,NewControls[i].chan);
		return ABORT;
		}
	if(kind != DMX_FADER && p_keyon != NULL && p_keyon[c.chan] != NULL && (*p_keyon[c.chan])[c.number]) {
		owner = InteractionKeyOwner(c.number,c.chan);
		if(verbose) InteractionProblem("« %s » ignored, because pad %d channel %d is already used by « %s »",line,c.number,c.chan,(owner != NULL) ? owner : "another instruction");
		return ABORT;
		}
	if(kind != DMX_CUEPAD) {
		if((c.target = (int*) malloc((size_t)(NFixtures + 1) * sizeof(int))) == NULL) return ABORT;
		if((c.n = DMXTargets(c.name,c.target)) == 0) {
			free(c.target);
			if(verbose) InteractionProblem("« %s » ignored: the lights file has no fixture or group named « %s »",line,c.name);
			return ABORT;
			}
		}
	if(kind != DMX_FADER) {
		if(p_keyon != NULL && p_keyon[c.chan] != NULL) (*p_keyon[c.chan])[c.number] = TRUE;
		InteractionKeyTaken(c.number,c.chan);
		}
	c.value = (kind == DMX_FADER) ? 127 : FALSE;
	NewControls[NNewControls++] = c;
	return OK;
ERR:
	if(verbose) InteractionProblem("« %s » is not a valid instruction for the lights, ignored. Example: %s",line,example);
	return ABORT;
	}

int DMXControlsApplied(void) {
	// Called by ApplyInteraction() once all lines have been read: the new controls replace the former ones, and keep the positions of
	// identical ones, since the file is applied again after each compilation
	int i, j;
	if(NNewControls == 0 && NControls == 0) return OK;
	if(DMXOn) DMXLock();
	for(i = 0; i < NNewControls; i++) for(j = 0; j < NControls; j++) {
		if(Controls[j].kind != NewControls[i].kind || Controls[j].chan != NewControls[i].chan || Controls[j].number != NewControls[i].number
			|| !DMXSame(Controls[j].name,NewControls[i].name)) continue;
		NewControls[i].value = Controls[j].value;
		NewControls[i].request = Controls[j].request;
		NewControls[i].done = Controls[j].done;
		}
	for(j = 0; j < NControls; j++) free(Controls[j].target);
	for(i = 0; i < NNewControls; i++) Controls[i] = NewControls[i];
	NControls = NNewControls;
	NNewControls = 0;
	if(DMXOn) DMXUnlock();
	return OK;
	}

int DMXFadersAssigned(void) {
	int i;
	for(i = 0; i < NControls; i++) if(Controls[i].kind == DMX_FADER) return TRUE;
	return FALSE;
	}

int DMXControllerInput(int c0,int c1,int c2) {
	// Called by Ctrl_adjust() (MIDI thread) for each controller received: OK if it is a fader of the lights
	int i;
	char names[100], text[200];
	names[0] = '\0';
	for(i = 0; i < NControls; i++) {
		if(Controls[i].kind != DMX_FADER || Controls[i].number != c1 || c0 != ControlChange + Controls[i].chan - 1) continue;
		Controls[i].value = c2;
		snprintf(names + strlen(names),sizeof(names) - strlen(names),"%s%s",(names[0] == '\0') ? "" : ", ",Controls[i].name);
		}
	if(names[0] == '\0') return MISSED;
	snprintf(text,sizeof(text),"Light %s = %d, %.0f%% (controller #%d channel %d)",names,c2,c2 / 1.27,c1,c0 - ControlChange + 1);
	InteractionReceived(text,TRUE);
	return OK;
	}

int DMXPadPressed(int key,int chan) {
	// Called by HandleInputEvent() (MIDI thread) for a key pressed: TRUE if it is a pad of the lights
	int i;
	char text[200];
	for(i = 0; i < NControls; i++) {
		if(Controls[i].kind == DMX_FADER || Controls[i].number != key || Controls[i].chan != chan) continue;
		if(Controls[i].kind == DMX_BLACKOUT) {
			Controls[i].value = !Controls[i].value;
			snprintf(text,sizeof(text),"Blackout%s%s %s (pad %d channel %d)",DMXSame(Controls[i].name,"all") ? "" : " ",
				DMXSame(Controls[i].name,"all") ? "" : Controls[i].name,Controls[i].value ? "ON" : "OFF",key,chan);
			}
		else {
			Controls[i].request++;
			snprintf(text,sizeof(text),"Cue %s (pad %d channel %d)",Controls[i].name,key,chan);
			}
		InteractionReceived(text,FALSE);
		return TRUE;
		}
	return FALSE;
	}

int DMXPad(int i,int* key,int* colour,int* state) {
	// The i-th pad of the lights, for PadGroups.c, which lights it. State: 1 dim, 2 lit, 3 blinking. FALSE after the last one
	int j;
	for(j = 0; j < NControls; j++) {
		if(Controls[j].kind == DMX_FADER || i-- > 0) continue;
		*key = Controls[j].number;
		*colour = Controls[j].colour;
		*state = !Controls[j].value ? 1 : (Controls[j].kind == DMX_BLACKOUT) ? 3 : 2;
		return TRUE;
		}
	return FALSE;
	}


// ================== Sending thread ==================

static void DMXPut16(unsigned char* p,int value) {
	p[0] = (unsigned char)((value >> 8) & 0xFF);
	p[1] = (unsigned char)(value & 0xFF);
	return;
	}

static int SACNPacket(unsigned char* packet,DMXUniverseData* u,int over) {
	// E1.31 data packet with the 512 channels. 'over' is TRUE at the end of the stream
	memset(packet,0,SACN_SIZE);
	// Root layer
	DMXPut16(&packet[0],16);				// Size of the preamble
	memcpy(&packet[4],"ASC-E1.17",9);
	DMXPut16(&packet[16],0x7000 | (SACN_SIZE - 16));	// Flags, and length from here
	packet[21] = 4;							// Vector: data
	memcpy(&packet[22],SACNSender,16);
	// Framing layer
	DMXPut16(&packet[38],0x7000 | (SACN_SIZE - 38));
	packet[43] = 2;							// Vector: levels of a universe
	strcpy((char*) &packet[44],"Bol Processor");	// Name of the source, 64 bytes
	packet[108] = 100;						// Default priority
	packet[111] = u->sequence;
	packet[112] = over ? 0x40 : 0;			// Option "stream terminated"
	DMXPut16(&packet[113],u->number + SACNShift);
	// DMP layer
	DMXPut16(&packet[115],0x7000 | (SACN_SIZE - 115));
	packet[117] = 2;						// Vector: set property
	packet[118] = 0xA1;						// Type of addresses and data
	DMXPut16(&packet[121],1);				// Increment of addresses
	DMXPut16(&packet[123],1 + DMX_CHANNELS);	// Start code (0) and channels
	memcpy(&packet[126],u->sent,(size_t) u->size);
	return SACN_SIZE;
	}

static void DMXLevelBytes(DMXUniverseData* u,double factor,int* changed) {
	// Bytes sent for the present levels. 'factor' (0 to 1) is applied to intensities
	int i;
	double x;
	unsigned char value;
	for(i = 0; i < u->size; i++) {
		x = u->level[i];
		if(u->fade[i]) x *= factor * u->gain[i];
		value = (unsigned char) floor(x * 2.55 + 0.5);
		if(value != u->sent[i]) {
			u->sent[i] = value;
			*changed = TRUE;
			}
		}
	return;
	}

static void DMXSendUniverse(DMXUniverseData* u,double factor,int force,int over) {
	// Art-Net or sACN packet if the levels have changed or the last packet is old
	unsigned char packet[SACN_SIZE];
	int length, changed = FALSE;
	struct sockaddr_in address = DMXAddress;
	UInt64 now = getClockTime();
	DMXLevelBytes(u,factor,&changed);
	if(SACN && changed) u->again = SACN_REPEAT;
	else if(u->again > 0) {
		u->again--;
		changed = TRUE;
		}
	if(force || (u->date == 0) || (now - u->date >= DMX_KEEPALIVE)) changed = TRUE;
	if(!changed) return;
	if(++(u->sequence) == 0 && !SACN) u->sequence = 1; // 0 means "no sequence" in Art-Net
	if(SACN) {
		length = SACNPacket(packet,u,over);
		if(SACNMulticast) address.sin_addr.s_addr = htonl(0xEFFF0000UL | (unsigned long)(u->number + SACNShift));
		if(sendto(DMXSocket,(const char*) packet,length,0,(struct sockaddr*) &address,sizeof(address)) < 0) SendErrors++;
		u->date = now;
		return;
		}
	length = u->size + (u->size % 2); // An even number, at least 2
	memcpy(packet,"Art-Net\0",8);
	packet[8] = 0x00; packet[9] = 0x50;	// OpDmx, low byte first
	packet[10] = 0; packet[11] = 14;	// Version of the protocol
	packet[12] = u->sequence;
	packet[13] = 0;						// Physical input port
	packet[14] = (unsigned char)(u->number & 0xFF);
	packet[15] = (unsigned char)((u->number >> 8) & 0x7F);
	packet[16] = (unsigned char)(length >> 8);
	packet[17] = (unsigned char)(length & 0xFF);
	memset(&packet[18],0,DMX_CHANNELS);
	memcpy(&packet[18],u->sent,(size_t) u->size);
	if(sendto(DMXSocket,(const char*) packet,18 + length,0,(struct sockaddr*) &DMXAddress,sizeof(DMXAddress)) < 0) SendErrors++;
	u->date = now;
	return;
	}

static void DMXSleep(void) {
#if defined(_WIN64)
	Sleep(DMX_PERIOD);
#else
	struct timespec ts;
	ts.tv_sec = 0;
	ts.tv_nsec = DMX_PERIOD * 1000000L;
	nanosleep(&ts,NULL);
#endif
	return;
	}

#if defined(_WIN64)
static DWORD WINAPI DMXThread(LPVOID arg) {
#else
static void* DMXThread(void* arg) {
#endif
	// Does not print messages, BPPrintMessage() being used by the main thread
	int i, k, last, lastpackets, started = FALSE, paused = FALSE;
	double factor, length;
	UInt64 fadestart = 0, now;
	(void) arg;
	SetRealTimeThread(TRUE); // Punctual wake-ups on MacOS. The thread uses very little time
	last = 0;
	lastpackets = SACN ? 3 + SACN_REPEAT : 3; // The last packet is sent 3 times since UDP may lose it. sACN: then the end of the stream
	while(last < lastpackets) {
		DMXLock();
		now = getClockTime();
		factor = 1.;
		if(Panic || EmergencyExit || Closing) {
			if(fadestart == 0) {
				fadestart = now;
				DMXReleaseEvents(); // Messages for a desk
				if(started) DMXTransport((DMXBlackout && Transport[ON_PANIC].nmessages > 0) ? ON_PANIC : ON_END);
				length = 0.;
				for(i = 0; i < NUniverses; i++) // No need to wait if the lights are off
					for(k = 0; k < Universes[i].size; k++)
						if(Universes[i].fade[k] && Universes[i].sent[k] > 0) length = StopFade;
				}
			if(DMXBlackout) length = 0.;
			factor = (length <= 0.) ? 0. : 1. - (double)(now - fadestart) / (1000. * length);
			if(factor <= 0.) {
				factor = 0.;
				last++;
				}
			}
		else {
			if(!started && ClockKnown) {
				started = TRUE;
				DMXTransport(ON_START);
				}
			if(started && Held != paused) {
				paused = Held;
				DMXTransport(paused ? ON_PAUSE : ON_CONTINUE);
				}
			DMXAdvance(ClockKnown && !Held,(double)((int64_t) now - ClockOrigin) / 1000. - DMXDelay,(double) now / 1000.);
			}
		DMXSetGains();
		for(i = 0; SendLevels && i < NUniverses; i++) DMXSendUniverse(&Universes[i],factor,last > 0,last > 3);
		DMXUnlock();
		if(last < lastpackets) DMXSleep();
		}
	return 0;
	}


// ================== Called by the main thread ==================

int DMXOption(const char* arg) {
	// Option "--dmx HOST[:PORT]" (Art-Net), "--dmx sacn:HOST[:PORT]" or "--dmx sacn" (multicast)
	const char *p;
	size_t length;
	SACN = SACNMulticast = FALSE;
	if(DMXSame(arg,"sacn")) {
		SACN = SACNMulticast = TRUE;
		DMXPortNumber = SACN_PORT;
		strcpy(DMXHost,"multicast");
		return OK;
		}
	if(strncmp(arg,"sacn:",5) == 0) {
		SACN = TRUE;
		arg += 5;
		}
	p = strrchr(arg,':');
	length = (p != NULL) ? (size_t)(p - arg) : strlen(arg);
	DMXPortNumber = SACN ? SACN_PORT : DMX_PORT;
	if(length == 0 || length >= sizeof(DMXHost)) return MISSED;
	if(p != NULL && (strspn(p + 1,"0123456789") != strlen(p + 1) || (DMXPortNumber = atoi(p + 1)) < 1 || DMXPortNumber > 65535)) return MISSED;
	memcpy(DMXHost,arg,length);
	DMXHost[length] = '\0';
	return OK;
	}

int DMXCueOSCOption(const char* arg) {
	// Option "--cue-osc HOST:PORT": destination of the OSC messages of the cues
	const char *p = strrchr(arg,':');
	size_t length;
	if(p == NULL) return MISSED;
	length = (size_t)(p - arg);
	if(length == 0 || length >= sizeof(CueOSCHost) || strspn(p + 1,"0123456789") != strlen(p + 1)) return MISSED;
	CueOSCPort = atoi(p + 1);
	if(CueOSCPort < 1 || CueOSCPort > 65535) return MISSED;
	memcpy(CueOSCHost,arg,length);
	CueOSCHost[length] = '\0';
	return OK;
	}

static int DMXResolve(const char* host,int port,struct sockaddr_in* address) {
	struct addrinfo hints, *result;
	memset(address,0,sizeof(struct sockaddr_in));
	address->sin_family = AF_INET;
	address->sin_port = htons((unsigned short) port);
	memset(&hints,0,sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_DGRAM;
	if(getaddrinfo(host,NULL,&hints,&result) != 0 || result == NULL) return FALSE;
	address->sin_addr = ((struct sockaddr_in*) result->ai_addr)->sin_addr;
	freeaddrinfo(result);
	return TRUE;
	}

static void DMXFlushMSC(void) {
	// Main thread: send the MIDI Show Control messages of the queue
	unsigned char queue[MSC_QUEUESIZE][MSC_MAXDATA];
	int length[MSC_QUEUESIZE], n, i, sent;
	if(DMXOn) DMXLock();
	n = NMSCQueue;
	memcpy(queue,MSCQueue,(size_t) n * MSC_MAXDATA);
	memcpy(length,MSCLength,sizeof(length));
	NMSCQueue = 0;
	if(DMXOn) DMXUnlock();
	for(i = 0; i < n; i++) {
		sent = rtMIDI ? SendSysExToOutputs(queue[i],length[i],FALSE) : 0;
		if(sent == 0 && !MSCWarned) {
			MSCWarned = TRUE;
			BPPrintMessage(0,odWarning,"=> The MIDI Show Control messages of the lights are not sent, because no MIDI output is connected\n");
			}
		}
	return;
	}

int DMXFileOption(int show,const char* path) {
	// Options "--dmxout FILE" (show) and "--cuesout FILE"
	if(path[0] == '\0') return MISSED;
	if(show) ShowFileName = path;
	else CuesFileName = path;
	return OK;
	}

static void SACNIdentifier(void) {
	// CID of this computer: the same at each performance, so that receivers don't take it for another source. FNV-1a hash of its name
	char name[256];
	int i, k;
	uint64_t h;
	memset(name,0,sizeof(name));
	if(gethostname(name,sizeof(name) - 1) != 0) strcpy(name,"BP3");
	for(k = 0; k < 2; k++) {
		h = 14695981039346656037ULL + (uint64_t) k;
		for(i = 0; name[i] != '\0'; i++) h = (h ^ (unsigned char) name[i]) * 1099511628211ULL;
		for(i = 0; i < 8; i++) SACNSender[8 * k + i] = (unsigned char)(h >> (8 * i));
		}
	SACNSender[6] = (SACNSender[6] & 0x0F) | 0x80; // UUID version 8 (own method), RFC 9562
	SACNSender[8] = (SACNSender[8] & 0x3F) | 0x80;
	return;
	}

int DMXDelayOption(const char* arg) {
	// Option "--dmx-delay MS": lights sent later (or earlier if negative) than the date of the score, to match the latency of the sound
	double x;
	if(!DMXNumber(arg,&x) || fabs(x) > 10000.) return MISSED;
	DMXDelay = (int) x;
	return OK;
	}

int DMXOpen(int realtime) {
	// Called once the options have been read. Problems are reported, and the performance goes on without lights
	int i, yes = 1;
	if(CuesFileName != NULL || ShowFileName != NULL) { // 2026-12-29
		if(realtime && !CsRTDumping()) BPPrintMessage(0,odWarning,"=> Options --cuesout and --dmxout are ignored in real time\n");
		else if(!DMXLoaded) BPPrintMessage(0,odWarning,"=> Options --cuesout and --dmxout are ignored: no light is described (option -li)\n");
		else DMXFileOn = TRUE;
		}
	if(DMXOn || CsRTDumping()) return OK;
	if(!realtime && DMXHost[0] != '\0') {
		BPPrintMessage(0,odWarning,"=> Option --dmx is ignored: lights are only controlled in real time\n");
		return OK;
		}
	if(!realtime) return OK;
	SendLevels = (DMXHost[0] != '\0' && NFixtures > 0);
	if(DMXHost[0] != '\0' && !SendLevels) BPPrintMessage(0,odWarning,"=> Option --dmx is ignored: no light is described (option -li)\n");
	SendOSCCues = (NOSCMessages > 0 && CueOSCHost[0] != '\0');
	if(NOSCMessages > 0 && !SendOSCCues) BPPrintMessage(0,odWarning,"=> The OSC messages of the lights are not sent: no address is given (option --cue-osc)\n");
	if(!SendLevels && !SendOSCCues && NMSCMessages == 0) return OK;
#if defined(_WIN64)
	WSADATA wsadata;
	if(WSAStartup(MAKEWORD(2,2),&wsadata) != 0) {
		BPPrintMessage(0,odError,"=> Could not start Windows sockets for the lights\n");
		return MISSED;
		}
#endif
	SACNShift = 0;
	if(SendLevels && SACN) {
		SACNIdentifier();
		for(i = 0; i < NUniverses; i++) if(Universes[i].number == 0) SACNShift = 1;
		if(SACNShift) BPPrintMessage(0,odInfo,"👉 Lights: sACN has no universe 0, so universe 0 of the lights file is sent as universe 1, 1 as 2, etc.\n");
		}
	if(SendLevels) {
		if(SACNMulticast) DMXResolve("127.0.0.1",DMXPortNumber,&DMXAddress); // Replaced by the address of each universe
		else if(!DMXResolve(DMXHost,DMXPortNumber,&DMXAddress)) {
			BPPrintMessage(0,odError,"=> Unknown address « %s » of the lights: they will not be controlled\n",DMXHost);
			SendLevels = FALSE;
			}
		}
	if(SendOSCCues && !DMXResolve(CueOSCHost,CueOSCPort,&CueOSCAddress)) {
		BPPrintMessage(0,odError,"=> Unknown address « %s » of the lighting desk: OSC messages will not be sent\n",CueOSCHost);
		SendOSCCues = FALSE;
		}
	if(!SendLevels && !SendOSCCues && NMSCMessages == 0) goto FAILED;
	if((DMXSocket = socket(AF_INET,SOCK_DGRAM,0)) == DMX_NOSOCKET) {
		BPPrintMessage(0,odError,"=> Could not create a UDP socket for the lights\n");
		goto FAILED;
		}
	setsockopt(DMXSocket,SOL_SOCKET,SO_BROADCAST,(const char*) &yes,sizeof(yes)); // Some interfaces are reached by a broadcast address
	Closing = Held = ClockKnown = FALSE;
	SetRealTimeThread(TRUE); // Its static variables are set here rather than by the thread
	SetRealTimeThread(FALSE);
#if defined(_WIN64)
	InitializeCriticalSection(&DMXMutex);
	DMXThreadId = CreateThread(NULL,0,DMXThread,NULL,0,NULL);
	DMXOn = (DMXThreadId != NULL);
#else
	DMXOn = (pthread_create(&DMXThreadId,NULL,DMXThread,NULL) == 0);
#endif
	if(!DMXOn) {
		BPPrintMessage(0,odError,"=> Could not start the control of lights\n");
		DMXclosesocket(DMXSocket);
		DMXSocket = DMX_NOSOCKET;
		goto FAILED;
		}
	if(SendOSCCues) BPPrintMessage(0,odInfo,"👉 Lights: sending the OSC messages of the cues to %s, UDP port %d\n",CueOSCHost,CueOSCPort);
	if(NMSCMessages > 0) BPPrintMessage(0,odInfo,"👉 Lights: sending MIDI Show Control messages to the MIDI outputs\n");
	if(SendLevels) BPPrintMessage(0,odInfo,"👉 Lights: sending %d DMX universe(s) by %s to %s, UDP port %d\n",NUniverses,SACN ? "sACN" : "Art-Net",SACNMulticast ? "all receivers (multicast)" : DMXHost,DMXPortNumber);
	return OK;
FAILED:
#if defined(_WIN64)
	WSACleanup();
#endif
	return MISSED;
	}

void DMXPoll(void) {
	// Called by stop(): tells the thread the clock time of date 0 of the score, and whether the performance is waiting
	UInt64 origin, now;
	int known;
	if(!DMXOn) return;
	origin = 0;
	if(CsoundRT) known = CsRTClock(&origin);
	else {
		known = (rtMIDI && !FirstNoteOn);
		origin = initTime + TimeStopped;
		}
	now = getClockTime();
	DMXLock();
	if(PausePlay || StopPlay) {
		if(!Held) {
			Held = TRUE;
			HeldOrigin = known ? (int64_t) origin : ClockOrigin;
			}
		HeldRelease = 0;
		}
	else {
		if(Held) {
			// The date 0 is moved just after the end of the pause: until then the lights would jump ahead by its duration
			if(HeldRelease == 0) HeldRelease = now;
			if((known && (int64_t) origin != HeldOrigin) || now - HeldRelease > DMX_RELEASE) Held = FALSE;
			}
		if(!Held && known) {
			ClockOrigin = (int64_t) origin;
			ClockKnown = TRUE;
			}
		}
	DMXUnlock();
	if(NMSCMessages > 0) DMXFlushMSC();
	return;
	}

static void DMXDumpAdd(double date,const char* text) {
	// Lines of option --rt-dump, sorted by date
	long i;
	if(NDump >= MaxDump) {
		long newmax = MaxDump + 256L;
		DMXDumpLine *p = (DMXDumpLine*) realloc(DumpLines,(size_t) newmax * sizeof(DMXDumpLine));
		if(p == NULL) return;
		DumpLines = p;
		MaxDump = newmax;
		}
	for(i = NDump; i > 0 && DumpLines[i - 1].date > date; i--) DumpLines[i] = DumpLines[i - 1];
	DumpLines[i].date = date;
	snprintf(DumpLines[i].text,sizeof(DumpLines[i].text),"%s",text);
	NDump++;
	return;
	}

static void DMXDumpCue(int icue,double start,double end) {
	int i, k;
	double t, t0, d, period;
	char text[2 * DMX_NAME + 100];
	DMXCue *cue = &Cues[icue];
	d = end - start;
	snprintf(text,sizeof(text),"cue %s %.4f",cue->name,d / 1000.);
	DMXDumpAdd(start,text);
	period = (cue->repeat > 0.) ? cue->repeat : d;
	for(i = 0; i < cue->ntracks; i++) {
		DMXTrack *track = &(cue->track[i]);
		t0 = 0.;
		for(k = 0; k < track->npoints; k++) { // Only the first period of a cue with "repeat"
			t = track->point[k].relative ? track->point[k].t * period : track->point[k].t;
			if(t < t0) t = t0;
			t0 = t;
			snprintf(text,sizeof(text),"level %s %s %g universe %d channel %d",Fixtures[track->fixture].name,
				Fixtures[track->fixture].param[track->param],track->point[k].level,Universes[track->universe].number,track->channel + 1);
			DMXDumpAdd(start + t,text);
			}
		}
	for(i = 0; i < cue->nmessages; i++) {
		t = cue->message[i].relative ? cue->message[i].t * d : cue->message[i].t;
		DMXDumpAdd(start + t,cue->message[i].text);
		}
	return;
	}

void DMXDumpUntil(FILE* ptr,double date) {
	// Option --rt-dump: write the lines dated at or before 'date' (seconds), or all of them if 'date' < 0
	long i;
	if(ptr == NULL || NDump == 0L) return;
	for(i = 0; i < NDump; i++) {
		if(date >= 0. && DumpLines[i].date > 1000. * date + 0.5) break;
		fprintf(ptr,"%.4f DMX %s\n",DumpLines[i].date / 1000.,DumpLines[i].text);
		}
	memmove(&DumpLines[0],&DumpLines[i],(size_t)(NDump - i) * sizeof(DMXDumpLine));
	NDump -= i;
	return;
	}

static void DMXCheckNames(void) {
	// Once: a cue that is not a terminal can't be played
	int i, j;
	DMXChecked = TRUE;
	for(i = 0; i < NCues; i++) {
		for(j = 2; j < Jbol; j++)
			if((*p_Bol)[j] != NULL && strcmp(*((*p_Bol)[j]),Cues[i].name) == 0) break;
		if(j >= Jbol) BPPrintMessage(0,odWarning,"=> Cue « %s » of the lights is not in the alphabet: it can't be played\n",Cues[i].name);
		}
	return;
	}

int DMXStartItem(int kmax,Milliseconds origin) {
	// Called by MakeSound() at the start of each performance of an item: queue the cues, i.e. the objects having the name of a cue.
	// 'origin' is the absolute date of date 0 of the item
	int icue, j, k;
	long i;
	double start, end;
	DMXEvent e;
	if(!DMXLoaded || !(DMXOn || DMXFileOn || CsRTDumping()) || ItemCapture || PlayPrototypeOn) return OK;
	if(DMXFileOn && !FileOriginKnown && !WriteMIDIfile) { // The date 0 of a MIDI file is given by DMXFileOrigin()
		FileOrigin = MIDIsetUpTime;
		FileOriginKnown = TRUE;
		}
	if(!DMXChecked) DMXCheckNames();
	for(k = 2; k <= kmax; k++) {
		if((j = (*p_Instance)[k].object) < 0) j = -j;
		if((double) origin + (*p_Instance)[k].endtime > FileEnd) FileEnd = (double) origin + (*p_Instance)[k].endtime;
		if(j < 2 || j >= Jbol || (*p_Bol)[j] == NULL) continue;
		for(icue = 0; icue < NCues; icue++)
			if(strcmp(*((*p_Bol)[j]),Cues[icue].name) == 0) break;
		if(icue >= NCues || Cues[icue].ntracks + Cues[icue].nmessages == 0) continue;
		start = (double) origin + (*p_Instance)[k].starttime;
		end = (double) origin + (*p_Instance)[k].endtime;
		if(end < start) end = start;
		if(CsoundRT) CsRTExtend(end / 1000.);
		if(CsRTDumping()) {
			DMXDumpCue(icue,start,end);
			if(!DMXFileOn) continue;
			}
		e.start = start;
		e.end = end;
		e.cue = icue;
		e.item = ItemNumber; // As in event lists
		e.started = e.live = FALSE;
		e.done = 0;
		if((e.from = (double*) calloc((size_t) Cues[icue].ntracks + 1,sizeof(double))) == NULL) {
			BPPrintMessage(0,odError,"=> Out of memory for the lights\n");
			return OK;
			}
		if(DMXOn) DMXLock(); // Without a thread (files), the mutex doesn't exist on Windows
		if(!DMXMoreEvents()) {
			if(DMXOn) DMXUnlock();
			free(e.from);
			BPPrintMessage(0,odError,"=> Out of memory for the lights\n");
			return OK;
			}
		e.id = ++EventId;
		for(i = NEvents; i > 0 && !Events[i - 1].started && Events[i - 1].start > start; i--) Events[i] = Events[i - 1];
		Events[i] = e;
		NEvents++;
		if(DMXOn) DMXUnlock();
		}
	return OK;
	}

int DMXPending(void) {
	// TRUE if cues have not started yet (with --rt-dump, if lines have not been written)
	long i;
	int result = FALSE;
	if(NDump > 0L) return TRUE;
	if(!DMXOn) return FALSE;
	DMXLock();
	for(i = 0; i < NEvents; i++) if(!Events[i].started) result = TRUE;
	DMXUnlock();
	return result;
	}

void DMXCancel(void) {
	// Forget all cues, the lights keeping their levels (e.g. a grammar changed during the performance)
	long i;
	NDump = 0L;
	if(!DMXOn) return;
	DMXLock();
	DMXReleaseEvents(); // Messages for a desk
	for(i = 0; i < NEvents; i++) free(Events[i].from);
	NEvents = 0L;
	LastDate = -1.e30;
	DMXUnlock();
	return;
	}

void DMXFileOrigin(Milliseconds date) {
	// Called by WriteMIDIbyte() for each event starting a track: the first one is the date 0 of the MIDI file
	if(FileOriginKnown) return;
	FileOrigin = (double) date;
	FileOriginKnown = TRUE;
	return;
	}

static void DMXWriteCues(void) {
	// Option "--cuesout": one line per cue, with tabulations
	FILE *ptr;
	long i;
	int minutes;
	double start, duration, t;
	if((ptr = my_fopen(1,CuesFileName,"w")) == NULL) {
		BPPrintMessage(0,odError,"=> Could not create the list of cues: %s\n",CuesFileName);
		return;
		}
	fprintf(ptr,"start\tstart (s)\tduration (s)\titem\tcue\n");
	for(i = 0; i < NEvents; i++) {
		start = (Events[i].start - FileOrigin) / 1000.;
		duration = (Events[i].end - Events[i].start) / 1000.;
		t = floor(fabs(start) * 1000. + 0.5) / 1000.;
		minutes = (int)(t / 60.);
		fprintf(ptr,"%s%d:%06.3f\t%.3f\t%.3f\t%ld\t%s\n",(start < -0.0005) ? "-" : "",minutes,t - 60. * minutes,start,duration,Events[i].item,Cues[Events[i].cue].name);
		}
	my_fclose(ptr);
	BPPrintMessage(0,odInfo,"👉 Lights: %ld cue(s) written to %s\n",NEvents,CuesFileName);
	return;
	}

static void DMXWriteShow(void) {
	// Option "--dmxout": the levels are calculated every DMX_PERIOD, as in real time, until the end of the cues and of the music, then the lights
	// are faded. Text file: "OLA Show", then the levels of a universe, the time (ms) until the next line of levels, etc.
	FILE *ptr;
	int i, k, changed, over;
	long t, last, n;
	double factor, end;
	end = FileEnd - FileOrigin;
	for(n = 0L; n < NEvents; n++) if(DMXEventEnd(&Events[n]) - FileOrigin > end) end = DMXEventEnd(&Events[n]) - FileOrigin;
	if((ptr = my_fopen(1,ShowFileName,"w")) == NULL) {
		BPPrintMessage(0,odError,"=> Could not create the file of the lights: %s\n",ShowFileName);
		return;
		}
	fprintf(ptr,"OLA Show\n");
	DMXSetGains(); // No fader: 1
	last = -1L;
	over = FALSE;
	for(t = 0L; !over; t += DMX_PERIOD) {
		factor = 1.;
		if((double) t < end) DMXAdvance(TRUE,(double) t + FileOrigin,0.);
		else {
			if((double) t < end + DMX_PERIOD) DMXAdvance(TRUE,end + FileOrigin,0.);
			factor = (StopFade <= 0.) ? 0. : 1. - ((double) t - end) / StopFade;
			if(factor <= 0.) {
				factor = 0.;
				over = TRUE;
				}
			}
		for(i = 0; i < NUniverses; i++) {
			changed = (t == 0L);
			DMXLevelBytes(&Universes[i],factor,&changed);
			if(!changed) continue;
			if(last >= 0L) fprintf(ptr,"%ld\n",t - last);
			last = t;
			fprintf(ptr,"%d ",Universes[i].number);
			for(k = 0; k < Universes[i].size; k++) fprintf(ptr,"%s%d",(k == 0) ? "" : ",",Universes[i].sent[k]);
			fprintf(ptr,"\n");
			}
		}
	if(ferror(ptr)) BPPrintMessage(0,odError,"=> The file of the lights is incomplete: %s\n",ShowFileName);
	my_fclose(ptr);
	BPPrintMessage(0,odInfo,"👉 Lights: levels of %d universe(s) written to %s\n",NUniverses,ShowFileName);
	return;
	}

void DMXClose(void) {
	// End of the performance: wait for the end of the cues, then fade the lights to black and stop the thread
	long n;
	int i, k;
	if(DMXOn) {
		if(rtMIDI && !CsoundRT && FirstNoteOn && DMXPending()) { // No note was played: the clock was not started
			FirstNoteOn = FALSE;
			initTime = getClockTime();
			}
		while(!Panic && !EmergencyExit) {
			if(((rtMIDI && !CsoundRT) ? MIDIflush(FALSE,FALSE) : stop(0,"DMXClose")) != OK) break; // MIDIflush() handles pauses and waits
			DMXLock();
			for(i = 0, n = 0L; i < NEvents; i++) if(!Events[i].live) n++; // A cue played by a pad doesn't delay the end
			if(!ClockKnown && !PausePlay && !StopPlay) n = 0L;
			DMXUnlock();
			if(n == 0L) break;
			DMXSleep();
			}
		DMXLock();
		Closing = TRUE;
		DMXUnlock();
#if defined(_WIN64)
		WaitForSingleObject(DMXThreadId,INFINITE);
		CloseHandle(DMXThreadId);
		DeleteCriticalSection(&DMXMutex);
#else
		pthread_join(DMXThreadId,NULL);
#endif
		DMXOn = FALSE;
		DMXFlushMSC(); // Last messages, the MIDI system being still open
		DMXclosesocket(DMXSocket);
		DMXSocket = DMX_NOSOCKET;
#if defined(_WIN64)
		WSACleanup();
#endif
		if(SendErrors > 0) BPPrintMessage(0,odWarning,"=> Lights: %d packet(s) could not be sent%s%s\n",SendErrors,SendLevels ? " to " : "",SendLevels ? DMXHost : "");
		}
	if(DMXFileOn) {
		DMXFileOn = FALSE;
		if(CuesFileName != NULL) DMXWriteCues(); // First, since the levels are calculated by consuming the events
		if(ShowFileName != NULL && NUniverses > 0) DMXWriteShow();
		}
	for(i = 0; i < NControls; i++) { // The pads are kept, for PadGroupsEnd()
		free(Controls[i].target);
		Controls[i].target = NULL;
		Controls[i].n = 0;
		Controls[i].value = FALSE;
		}
	for(n = 0; n < NEvents; n++) free(Events[n].from);
	free(Events); Events = NULL;
	NEvents = MaxEvents = 0L;
	free(DumpLines); DumpLines = NULL;
	NDump = MaxDump = 0L;
	for(i = 0; i < NCues; i++) {
		for(k = 0; k < Cues[i].ntracks; k++) free(Cues[i].track[k].point);
		free(Cues[i].track);
		free(Cues[i].message);
		}
	for(i = 0; i < NTRANSPORTS; i++) {
		free(Transport[i].message);
		Transport[i].message = NULL;
		Transport[i].nmessages = 0;
		}
	NOSCMessages = NMSCMessages = 0;
	for(i = 0; i < NGroups; i++) free(Groups[i].fixture);
	for(i = 0; i < NFixtures; i++) free(Fixtures[i].param);
	free(Cues); free(Groups); free(Fixtures); free(Universes);
	Cues = NULL; Groups = NULL; Fixtures = NULL; Universes = NULL;
	NCues = NGroups = NFixtures = NUniverses = 0;
	DMXLoaded = FALSE;
	return;
	}
