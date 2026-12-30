// OSCInput.c (BP3)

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

// OSC input (2026-12-19, Claude)
// Option "--osc-in PORT[@ADDRESS]" opens a UDP port receiving OSC messages (address 127.0.0.1 by default, 0.0.0.0 for the network).
// They are read by OSCInputPoll(), called by ListenToEvents() in the main thread, so at every call of stop().
// Messages imitating MIDI are given to HandleInputEvent() as MIDI messages, so the tasks of interaction files (-in),
// waits, synchro tags, groups of pads and controls of instruments work as with a MIDI input:
//   /bp/note KEY VELOCITY [CHANNEL]     NoteOn (velocity 0 = key released)
//   /bp/off KEY [CHANNEL]               key released
//   /bp/cc CONTROLLER VALUE [CHANNEL]   ControlChange
//   /bp/bend VALUE [CHANNEL]            pitch bend 0..16383 (8192 = centre)
//   /bp/pressure VALUE [CHANNEL]        channel pressure
//   /bp/midi STATUS DATA1 DATA2         any MIDI message of 1 to 3 bytes (or one argument of OSC type 'm')
//   /bp/start, /bp/continue, /bp/stop   MIDI Start, Continue, Stop
// Channels are 1..16, 1 by default. Numbers may be int32, float32, double, int64 (floats are rounded).
// Other messages:
//   /bp/K INDEX VALUE                   same as the script instruction "Set parameter K<INDEX> = <VALUE>"
//   /bp/script "INSTRUCTION"            executes a script instruction (only from this computer)
//   /bp/space                           the space bar, ending _script(Wait for Space)
//   /bp/quit                            stops the performance, as the STOP button
//   /bp/ping                            answered with /bp/pong to the sender
// Bundles are read element by element, as they arrive (time tags are ignored).
// The same messages are accepted on the socket that sends notes in real-time SuperCollider and OSC (CsRTReceive()), so that
// a program receiving them (Max, Pd, a robot) may answer to the address the notes come from.
// Replies of SuperCollider (scsynth) on that socket: /fail (errors, e.g. "SynthDef not found") are shown, once per text;
// /status is sent every 2 seconds during a performance, and /status.reply gives the load of the server (CPU).

#ifndef _H_BP3
#include "-BP3.h"
#endif

#include "-BP3decl.h"
#include <stdint.h>

#if defined(_WIN64)
	#include <winsock2.h>
	#include <ws2tcpip.h>
	typedef SOCKET OSCInSocket;
	#define OSCIN_NOSOCKET INVALID_SOCKET
	#define OSCIn_close closesocket
#else
	#include <sys/types.h>
	#include <sys/socket.h>
	#include <sys/select.h>
	#include <netinet/in.h>
	#include <arpa/inet.h>
	#include <unistd.h>
	typedef int OSCInSocket;
	#define OSCIN_NOSOCKET (-1)
	#define OSCIn_close close
#endif

#define OSCIN_MAXPACKET 65536
#define OSCIN_MAXARGS 16
#define OSCIN_MAXPERPOLL 64			// packets read at most at each call of OSCInputPoll()
#define OSCIN_MAXSAID 50			// addresses not understood, reported once each
#define SCRT_MAXFAILTEXTS 20		// different errors of SuperCollider shown
#define SCRT_STATUSINTERVAL 2000000	// microseconds between two /status
#define SCRT_CPUWARNING 90.			// peak CPU (%) of the server above which a warning is given
#define SCRT_CPUWARNINGINTERVAL 10000000	// microseconds between two such warnings

typedef struct {
	char type;			// 'n' number, 's' string, 'm' MIDI message (4 bytes), 'T' true, 'F' false, 'N' nil
	double number;
	const char* string;
	unsigned char midi[4];
	} OSCArg;

static OSCInSocket OSCInSock = OSCIN_NOSOCKET;
static int OSCInPort = 0;
static char OSCInHost[64] = "127.0.0.1";
static int OSCInDispatching = FALSE;	// TRUE while a message received by OSC is given to HandleInputEvent() (see OSCInputLabel())
static int OSCInBusy = FALSE;
static int OSCInQuit = FALSE;
static int OSCInSpace = FALSE;
static char* OSCInSaid[OSCIN_MAXSAID];
static int OSCInNumberSaid = 0;
static long OSCInReceived = 0L;
// 2026-12-20 Programs that sent OSC input (e.g. TouchOSC), which receive the lights of the pads (OSCInputLight())
#define OSCIN_MAXPEERS 4
static struct sockaddr_in OSCInPeer[OSCIN_MAXPEERS];
static UInt64 OSCInPeerTime[OSCIN_MAXPEERS];
static int OSCInPeers = 0;
static int OSCInPeersChanged = FALSE;

static char* SCFailText[SCRT_MAXFAILTEXTS];
static long SCFailCount[SCRT_MAXFAILTEXTS];
static int SCFailTexts = 0;
static long SCFailOthers = 0L;
static UInt64 SCStatusNext = 0, SCStatusFirst = 0, SCCPUWarned = 0;
static int SCStatusAnswered = FALSE, SCSaidNoAnswer = FALSE;
static double SCMaxAverageCPU = 0., SCMaxPeakCPU = 0.;
#define SCRT_MAXDEFSUSED 64
static char* SCDefUsed[SCRT_MAXDEFSUSED];	// SynthDefs of the notes sent, named when the server doesn't find one
static int SCDefsUsed = 0;
static long SCHighCPU = 0L;

static void OSCInPacket(const unsigned char* data,int length,struct sockaddr_in* from,int reply_socket);
static void OSCInMessage(const unsigned char* data,int length,struct sockaddr_in* from,int reply_socket);
static void OSCInDispatch(const char* address,OSCArg* args,int nargs,struct sockaddr_in* from,int reply_socket);
static void SCReply(const char* address,OSCArg* args,int nargs);


// ------------------------------- Option, opening and closing -------------------------------

int OSCInputOption(const char* arg) {
	// Called by ParsePostInitArgs() for "--osc-in PORT[@ADDRESS]"
	const char *at;
	int port;
	if(arg == NULL || !isdigit((unsigned char) arg[0])) return ABORT;
	port = atoi(arg);
	if(port < 1 || port > 65535) return ABORT;
	at = strchr(arg,'@');
	if(at != NULL) {
		if(strlen(at + 1) == 0 || strlen(at + 1) >= sizeof(OSCInHost)) return ABORT;
		strcpy(OSCInHost,at + 1);
		}
	OSCInPort = port;
	return OK;
	}


int OSCInputOn(void) {
	return (OSCInSock != OSCIN_NOSOCKET);
	}


int OSCInputOpen(int realtime) {
	// Called by ParsePostInitArgs(), before the MIDI system is opened: OSC input makes BP3 interactive, as a MIDI input does.
	// 'realtime': real-time MIDI, Csound, SuperCollider or OSC, without --rt-dump
	struct sockaddr_in address;
	if(OSCInPort == 0 || OSCInputOn()) return OK;
	if(!realtime) {
		BPPrintMessage(0,odWarning,"👉 Option --osc-in is ignored: OSC input acts only in real time (real-time MIDI, Csound, SuperCollider or OSC)\n");
		return OK;
		}
#if defined(_WIN64)
	{
		WSADATA wsadata;
		if(WSAStartup(MAKEWORD(2,2),&wsadata) != 0) {
			BPPrintMessage(0,odError,"=> Could not start Windows sockets for OSC input\n");
			return ABORT;
			}
	}
#endif
	OSCInSock = socket(AF_INET,SOCK_DGRAM,0);
	if(OSCInSock == OSCIN_NOSOCKET) {
		BPPrintMessage(0,odError,"=> Could not create a UDP socket for OSC input\n");
		return ABORT;
		}
	memset(&address,0,sizeof(address));
	address.sin_family = AF_INET;
	address.sin_port = htons((unsigned short) OSCInPort);
	if(inet_pton(AF_INET,OSCInHost,&address.sin_addr) != 1) {
		BPPrintMessage(0,odError,"=> Incorrect address « %s » for OSC input: write it as numbers, e.g. 127.0.0.1 (this computer) or 0.0.0.0 (all networks)\n",OSCInHost);
		OSCInputClose();
		return ABORT;
		}
	if(bind(OSCInSock,(struct sockaddr*) &address,sizeof(address)) < 0) {
		BPPrintMessage(0,odError,"=> Could not receive OSC on UDP port %d of %s: the port may be used by another program\n",OSCInPort,OSCInHost);
		OSCInputClose();
		return ABORT;
		}
	{
		int size = OSCIN_MAXPACKET;
		setsockopt(OSCInSock,SOL_SOCKET,SO_RCVBUF,(const char*)&size,sizeof(size));
	}
	if(!Interactive) BPPrintMessage(0,odInfo,"OSC input makes BP3 interactive\n");
	Interactive = TRUE;
	BPPrintMessage(0,odInfo,"OSC input: receiving messages /bp/... on UDP port %d of %s\n",OSCInPort,
		(strcmp(OSCInHost,"127.0.0.1") == 0) ? "this computer" : OSCInHost);
	return OK;
	}


void OSCInputClose(void) {
	int i;
	if(OSCInSock != OSCIN_NOSOCKET) {
		OSCIn_close(OSCInSock);
		OSCInSock = OSCIN_NOSOCKET;
#if defined(_WIN64)
		WSACleanup();
#endif
		if(OSCInReceived > 0L) BPPrintMessage(0,odInfo,"OSC input: %ld message(s) received\n",OSCInReceived);
		}
	for(i = 0; i < OSCInNumberSaid; i++) free(OSCInSaid[i]);
	OSCInNumberSaid = 0;
	OSCInPeers = 0;
	OSCInPeersChanged = FALSE;
	for(i = 0; i < SCFailTexts; i++) free(SCFailText[i]);
	SCFailTexts = 0;
	for(i = 0; i < SCDefsUsed; i++) free(SCDefUsed[i]);
	SCDefsUsed = 0;
	return;
	}


// ------------------------------- Reading -------------------------------

static int OSCInReadable(OSCInSocket s) {
	// TRUE if a packet can be read without waiting. select() leaves the socket blocking, as the sending socket of CsoundRealTime.c must stay
	fd_set set;
	struct timeval tv;
	if(s == OSCIN_NOSOCKET) return FALSE;
	FD_ZERO(&set);
	FD_SET(s,&set);
	tv.tv_sec = 0;
	tv.tv_usec = 0;
	return (select((int) s + 1,&set,NULL,NULL,&tv) > 0 && FD_ISSET(s,&set));
	}


void OSCInputPoll(void) {
	// Called by ListenToEvents() (main thread): reads the packets received on the OSC input and on the socket of real-time SuperCollider and OSC
	static unsigned char buffer[OSCIN_MAXPACKET];
	struct sockaddr_in from;
	int n, count;
	UInt64 now;
#if defined(_WIN64)
	int fromlen;
#else
	socklen_t fromlen;
#endif
	if(OSCInBusy) return; // A script instruction received by OSC calls stop(), hence this function
	OSCInBusy = TRUE;
	count = 0;
	while(count < OSCIN_MAXPERPOLL && OSCInReadable(OSCInSock)) {
		fromlen = sizeof(from);
		n = (int) recvfrom(OSCInSock,(char*) buffer,sizeof(buffer),0,(struct sockaddr*) &from,&fromlen);
		if(n <= 0) break;
		OSCInPacket(buffer,n,&from,FALSE);
		count++;
		}
	count = 0;
	while(count < OSCIN_MAXPERPOLL && (n = CsRTReceive(buffer,sizeof(buffer),&from)) > 0) {
		OSCInPacket(buffer,n,&from,TRUE);
		count++;
		}
	// Load of the SuperCollider server during a performance
	if(SuperColliderRT && CsRTPlaying()) {
		now = getClockTime();
		if(SCStatusFirst == 0) SCStatusFirst = now;
		if(now >= SCStatusNext) {
			static const unsigned char status[12] = {'/','s','t','a','t','u','s',0,',',0,0,0};
			SCStatusNext = now + SCRT_STATUSINTERVAL;
			CsRTSendRaw(status,sizeof(status));
			}
		if(!SCStatusAnswered && !SCSaidNoAnswer && now > SCStatusFirst + 5000000) {
			SCSaidNoAnswer = TRUE;
			BPPrintMessage(0,odWarning,"=> The SuperCollider server doesn't answer /status: it may not be running, or it can't play (e.g. the sound card is used by another program)\n");
			}
		}
	OSCInBusy = FALSE;
	return;
	}


// ------------------------------- Decoding -------------------------------

static uint32_t OSCInU32(const unsigned char* p) {
	return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | (uint32_t) p[3];
	}


static int OSCInString(const unsigned char* data,int length,int* i,const char** s) {
	// A string ends with 1 to 4 null bytes, its length being a multiple of 4
	int start = *i, k;
	for(k = start; k < length && data[k] != '\0'; k++);
	if(k >= length) return FALSE;
	*s = (const char*)(data + start);
	*i = start + ((k - start + 4) & ~3);
	return (*i <= length);
	}


static void OSCInPacket(const unsigned char* data,int length,struct sockaddr_in* from,int reply_socket) {
	int i, size;
	if(length < 4) return;
	if(length >= 16 && memcmp(data,"#bundle",8) == 0) {
		// Elements of a bundle (time tag ignored: messages act when they arrive)
		i = 16;
		while(i + 4 <= length) {
			size = (int) OSCInU32(data + i);
			i += 4;
			if(size <= 0 || i + size > length) break;
			OSCInPacket(data + i,size,from,reply_socket);
			i += size;
			}
		return;
		}
	if(data[0] == '/') OSCInMessage(data,length,from,reply_socket);
	return;
	}


static void OSCInMessage(const unsigned char* data,int length,struct sockaddr_in* from,int reply_socket) {
	const char *address, *tags, *s;
	OSCArg args[OSCIN_MAXARGS];
	int i, nargs, t;
	uint32_t u;
	float f;
	double d;
	uint64_t u64;

	i = 0;
	if(!OSCInString(data,length,&i,&address)) return;
	nargs = 0;
	if(i >= length) tags = ","; // Former OSC without type tags: no arguments
	else if(!OSCInString(data,length,&i,&tags) || tags[0] != ',') return;
	for(t = 1; tags[t] != '\0' && nargs < OSCIN_MAXARGS; t++) {
		args[nargs].string = NULL;
		args[nargs].number = 0.;
		switch(tags[t]) {
			case 'i':
				if(i + 4 > length) return;
				args[nargs].type = 'n'; args[nargs].number = (double)(int32_t) OSCInU32(data + i); i += 4;
				break;
			case 'f':
				if(i + 4 > length) return;
				u = OSCInU32(data + i); memcpy(&f,&u,4);
				args[nargs].type = 'n'; args[nargs].number = (double) f; i += 4;
				break;
			case 'h': case 'd': case 't':
				if(i + 8 > length) return;
				u64 = ((uint64_t) OSCInU32(data + i) << 32) | (uint64_t) OSCInU32(data + i + 4);
				if(tags[t] == 'd') { memcpy(&d,&u64,8); args[nargs].number = d; }
				else args[nargs].number = (double)(int64_t) u64;
				args[nargs].type = 'n'; i += 8;
				break;
			case 's': case 'S':
				if(!OSCInString(data,length,&i,&s)) return;
				args[nargs].type = 's'; args[nargs].string = s;
				break;
			case 'c':
				if(i + 4 > length) return;
				args[nargs].type = 'n'; args[nargs].number = (double) OSCInU32(data + i); i += 4;
				break;
			case 'm':
				if(i + 4 > length) return;
				args[nargs].type = 'm'; memcpy(args[nargs].midi,data + i,4); i += 4;
				break;
			case 'r':
				if(i + 4 > length) return;
				args[nargs].type = 'n'; args[nargs].number = (double) OSCInU32(data + i); i += 4;
				break;
			case 'b':
				if(i + 4 > length) return;
				u = OSCInU32(data + i); i += 4;
				i += (int)((u + 3) & ~3U);
				if(i > length) return;
				args[nargs].type = 'N';
				break;
			case 'T': args[nargs].type = 'n'; args[nargs].number = 1.; break;
			case 'F': args[nargs].type = 'n'; args[nargs].number = 0.; break;
			case 'N': case 'I': args[nargs].type = 'N'; break;
			case '[': case ']': continue; // Arrays: their elements are read as arguments
			default: return; // Unknown type: the rest can't be read
			}
		nargs++;
		}
	if(strncmp(address,"/bp/",4) == 0) {
		if(Interactive && OSCInputOn()) OSCInDispatch(address,args,nargs,from,reply_socket);
		return;
		}
	if(reply_socket && SuperColliderRT) SCReply(address,args,nargs);
	return;
	}


// ------------------------------- Messages /bp/... -------------------------------

static void OSCInProblem(const char* address,const char* format,...) {
	// Reported once for each address
	char text[300];
	va_list args;
	int i;
	for(i = 0; i < OSCInNumberSaid; i++) if(strcmp(OSCInSaid[i],address) == 0) return;
	if(OSCInNumberSaid >= OSCIN_MAXSAID) return; // Enough said
	if((OSCInSaid[OSCInNumberSaid] = (char*) malloc(strlen(address) + 1)) == NULL) return;
	strcpy(OSCInSaid[OSCInNumberSaid++],address);
	if(OSCInNumberSaid == OSCIN_MAXSAID) {
		BPPrintMessage(0,odWarning,"=> OSC input: too many incorrect messages, the next ones won't be reported\n");
		return;
		}
	va_start(args,format);
	vsnprintf(text,sizeof(text),format,args);
	va_end(args);
	BPPrintMessage(0,odWarning,"=> OSC input: %s %s\n",address,text);
	return;
	}


static int OSCInInt(OSCArg* args,int nargs,int k,int deflt,int min,int max,int* value) {
	// Argument k as an integer within min..max, or 'deflt' if missing (deflt < min: required)
	double x;
	if(k >= nargs || args[k].type == 'N') {
		if(deflt < min) return FALSE;
		*value = deflt;
		return TRUE;
		}
	if(args[k].type == 's' && args[k].string != NULL) x = atof(args[k].string);
	else if(args[k].type == 'n') x = args[k].number;
	else return FALSE;
	x = floor(x + 0.5);
	if(x < (double) min || x > (double) max) return FALSE;
	*value = (int) x;
	return TRUE;
	}


static void OSCInMIDI(unsigned char status,unsigned char data1,unsigned char data2,int length) {
	// A MIDI message received by OSC, given to HandleInputEvent() as if it came from a MIDI input
	MIDI_Event e;
	unsigned char bytes[3];
	bytes[0] = status; bytes[1] = data1; bytes[2] = data2;
	memset(&e,0,sizeof(e));
#if defined(__APPLE__)
	{
		MIDIPacket packet;
		memset(&packet,0,sizeof(packet));
		packet.length = (UInt16) length;
		memcpy(packet.data,bytes,(size_t) length);
		OSCInDispatching = TRUE;
		HandleInputEvent(&packet,&e,0);
		OSCInDispatching = FALSE;
	}
#else
	{
		MIDIPacket packet;
		packet.data = bytes;
		packet.length = length;
		packet.timestamp = 0;
		OSCInDispatching = TRUE;
		HandleInputEvent(&packet,&e,0);
		OSCInDispatching = FALSE;
	}
#endif
	return;
	}


static int OSCInValidText(const char* s) {
	// TRUE if s is UTF-8 without control characters
	const unsigned char* p = (const unsigned char*) s;
	int n, k;
	while(*p) {
		if(*p < 32 || *p == 127) return FALSE;
		if(*p < 0x80) { p++; continue; }
		if((*p & 0xE0) == 0xC0) n = 1;
		else if((*p & 0xF0) == 0xE0) n = 2;
		else if((*p & 0xF8) == 0xF0) n = 3;
		else return FALSE;
		for(k = 1; k <= n; k++) if((p[k] & 0xC0) != 0x80) return FALSE;
		p += n + 1;
		}
	return TRUE;
	}


static int OSCInFromThisComputer(struct sockaddr_in* from) {
	return (from != NULL && (ntohl(from->sin_addr.s_addr) >> 24) == 127);
	}


static void OSCInReplyPong(struct sockaddr_in* from,int reply_socket) {
	static const unsigned char pong[12] = {'/','b','p','/','p','o','n','g',0,0,0,0};
	unsigned char message[16];
	memcpy(message,pong,12);
	message[12] = ','; message[13] = message[14] = message[15] = 0;
	if(reply_socket) CsRTSendRaw(message,16);
	else if(from != NULL) sendto(OSCInSock,(const char*) message,16,0,(struct sockaddr*) from,sizeof(*from));
	return;
	}


static void OSCInAddPeer(struct sockaddr_in* from) {
	// 2026-12-20 The sender of a message received on the OSC input will receive the lights of the pads
	int i,oldest;
	UInt64 now = getClockTime();
	for(i = 0; i < OSCInPeers; i++)
		if(OSCInPeer[i].sin_addr.s_addr == from->sin_addr.s_addr && OSCInPeer[i].sin_port == from->sin_port) {
			OSCInPeerTime[i] = now;
			return;
			}
	if(OSCInPeers < OSCIN_MAXPEERS) i = OSCInPeers++;
	else {
		for(i = oldest = 0; i < OSCIN_MAXPEERS; i++) if(OSCInPeerTime[i] < OSCInPeerTime[oldest]) oldest = i;
		i = oldest;
		}
	OSCInPeer[i] = (*from);
	OSCInPeerTime[i] = now;
	OSCInPeersChanged = TRUE;
	return;
	}


int OSCInputLightsRefresh(void) {
	// 2026-12-20 Called by PadGroupsPoll(): TRUE once after a new program sent OSC input, so that it gets all the lights
	if(!OSCInPeersChanged) return FALSE;
	OSCInPeersChanged = FALSE;
	return TRUE;
	}


void OSCInputLight(int key,int state,int colour) {
	// 2026-12-20 "/bp/light KEY STATE COLOUR" (STATE 0 off, 1 dim, 2 lit, 3 blinking; COLOUR as the velocity lighting a pad of the
	// APC mini mk2) sent to each program that sent OSC input, at the port it sent from and at the port of the OSC input + 1
	// (Receive Port of TouchOSC, which may send from another port)
	unsigned char message[32];
	struct sockaddr_in to[2 * OSCIN_MAXPEERS];
	int i,k,n,v[3];
	if(OSCInSock == OSCIN_NOSOCKET || OSCInPeers == 0) return;
	memset(message,0,sizeof(message));
	memcpy(message,"/bp/light",9);	// 12 bytes with padding
	memcpy(message + 12,",iii",4);	// 8 bytes with padding
	v[0] = key; v[1] = state; v[2] = colour;
	for(k = 0; k < 3; k++) {
		uint32_t x = (uint32_t) v[k];
		message[20 + 4 * k] = (unsigned char)(x >> 24);
		message[21 + 4 * k] = (unsigned char)(x >> 16);
		message[22 + 4 * k] = (unsigned char)(x >> 8);
		message[23 + 4 * k] = (unsigned char) x;
		}
	n = 0;
	for(i = 0; i < 2 * OSCInPeers; i++) {
		struct sockaddr_in dest = OSCInPeer[i / 2];
		if(i % 2 == 1) dest.sin_port = htons((unsigned short)((OSCInPort < 65535) ? OSCInPort + 1 : OSCInPort));
		for(k = 0; k < n; k++)
			if(to[k].sin_addr.s_addr == dest.sin_addr.s_addr && to[k].sin_port == dest.sin_port) break;
		if(k < n) continue;
		to[n++] = dest;
		sendto(OSCInSock,(const char*) message,sizeof(message),0,(struct sockaddr*) &dest,sizeof(dest));
		}
	return;
	}


static void OSCInDispatch(const char* address,OSCArg* args,int nargs,struct sockaddr_in* from,int reply_socket) {
	const char* name;
	int a, b, chan, r, idummy;
	long jdummy;
	char text[MAXLIN];
	char** p_line;

	name = address + 4;
	if(!reply_socket && from != NULL) OSCInAddPeer(from);
	if(strcmp(name,"ping") != 0 && strcmp(name,"pong") != 0) OSCInReceived++; // TouchOSC layouts send /bp/ping every 2 seconds
	chan = 1;
	if(strcmp(name,"note") == 0) {
		if(!OSCInInt(args,nargs,0,-1,0,127,&a) || !OSCInInt(args,nargs,1,-1,0,127,&b) || !OSCInInt(args,nargs,2,1,1,16,&chan)) {
			OSCInProblem(address,"needs a key (0..127), a velocity (0..127) and optionally a channel (1..16)");
			return;
			}
		OSCInMIDI((unsigned char)(NoteOn + chan - 1),(unsigned char) a,(unsigned char) b,3);
		return;
		}
	if(strcmp(name,"off") == 0) {
		// Sent as a NoteOn of velocity 0: a NoteOff with a velocity would be taken as a key pressed by HandleInputEvent()
		if(!OSCInInt(args,nargs,0,-1,0,127,&a) || !OSCInInt(args,nargs,1,1,1,16,&chan)) {
			OSCInProblem(address,"needs a key (0..127) and optionally a channel (1..16)");
			return;
			}
		OSCInMIDI((unsigned char)(NoteOn + chan - 1),(unsigned char) a,0,3);
		return;
		}
	if(strcmp(name,"cc") == 0) {
		if(!OSCInInt(args,nargs,0,-1,0,127,&a) || !OSCInInt(args,nargs,1,-1,0,127,&b) || !OSCInInt(args,nargs,2,1,1,16,&chan)) {
			OSCInProblem(address,"needs a controller (0..127), a value (0..127) and optionally a channel (1..16)");
			return;
			}
		OSCInMIDI((unsigned char)(ControlChange + chan - 1),(unsigned char) a,(unsigned char) b,3);
		return;
		}
	if(strcmp(name,"bend") == 0) {
		if(!OSCInInt(args,nargs,0,-1,0,16383,&a) || !OSCInInt(args,nargs,1,1,1,16,&chan)) {
			OSCInProblem(address,"needs a value (0..16383, 8192 = centre) and optionally a channel (1..16)");
			return;
			}
		OSCInMIDI((unsigned char)(PitchBend + chan - 1),(unsigned char)(a & 127),(unsigned char)(a >> 7),3);
		return;
		}
	if(strcmp(name,"pressure") == 0) {
		if(!OSCInInt(args,nargs,0,-1,0,127,&a) || !OSCInInt(args,nargs,1,1,1,16,&chan)) {
			OSCInProblem(address,"needs a value (0..127) and optionally a channel (1..16)");
			return;
			}
		OSCInMIDI((unsigned char)(ChannelPressure + chan - 1),(unsigned char) a,0,2);
		return;
		}
	if(strcmp(name,"midi") == 0) {
		int status, d1, d2;
		if(nargs >= 1 && args[0].type == 'm') { // OSC type 'm': port, status, data1, data2
			status = args[0].midi[1]; d1 = args[0].midi[2]; d2 = args[0].midi[3];
			}
		else if(!OSCInInt(args,nargs,0,-1,128,255,&status) || !OSCInInt(args,nargs,1,0,0,127,&d1) || !OSCInInt(args,nargs,2,0,0,127,&d2)) {
			OSCInProblem(address,"needs a status byte (128..255) and its data bytes (0..127)");
			return;
			}
		if(status < 128 || d1 > 127 || d2 > 127 || status == SystemExclusive) {
			OSCInProblem(address,"received an incorrect MIDI message");
			return;
			}
		OSCInMIDI((unsigned char) status,(unsigned char) d1,(unsigned char) d2,
			(status >= 0xF0) ? 1 : (((status & 0xF0) == ProgramChange || (status & 0xF0) == ChannelPressure) ? 2 : 3));
		return;
		}
	if(strcmp(name,"start") == 0) { OSCInMIDI(Start,0,0,1); return; }
	if(strcmp(name,"continue") == 0) { OSCInMIDI(Continue,0,0,1); return; }
	if(strcmp(name,"stop") == 0) { OSCInMIDI(Stop,0,0,1); return; }
	if(strcmp(name,"K") == 0 || strcmp(name,"k") == 0) {
		if(!OSCInInt(args,nargs,0,-1,1,MAXPARAMCTRL - 1,&a) || !OSCInInt(args,nargs,1,-1,0,INT_MAX,&b)) {
			OSCInProblem(address,"needs the index of a parameter K (1..%d) and an integer value",MAXPARAMCTRL - 1);
			return;
			}
		snprintf(text,sizeof(text),"Set parameter K%d = %d",a,b);
		goto EXECUTE;
		}
	if(strcmp(name,"script") == 0) {
		if(nargs < 1 || args[0].type != 's' || args[0].string == NULL || args[0].string[0] == '\0') {
			OSCInProblem(address,"needs a script instruction, as a string");
			return;
			}
		if(!OSCInValidText(args[0].string)) {
			OSCInProblem(address,"received a text which is not valid UTF-8, or contains control characters");
			return;
			}
		if(!OSCInFromThisComputer(from)) {
			OSCInProblem(address,"is only accepted from this computer");
			return;
			}
		strncpy(text,args[0].string,sizeof(text) - 1);
		text[sizeof(text) - 1] = '\0';
		goto EXECUTE;
		}
	if(strcmp(name,"space") == 0) {
		if(WaitForSpace) {
			OSCInSpace = TRUE;
			InteractionReceived("Space bar (OSC /bp/space)",FALSE);
			}
		return;
		}
	if(strcmp(name,"quit") == 0) {
		OSCInQuit = TRUE;
		return;
		}
	if(strcmp(name,"ping") == 0) {
		OSCInReplyPong(from,reply_socket);
		return;
		}
	if(strcmp(name,"pong") == 0) return;
	OSCInProblem(address,"is not understood (see the list of OSC messages in the help, entry \"OSC input\")");
	return;

EXECUTE:
	if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"👉 OSC %s: executing « %s »\n",address,text);
	p_line = NULL;
	if(MystrcpyStringToHandle(&p_line,text) != OK) return;
	jdummy = 0L;
	ScriptReceived = TRUE; // 2026-12-30 See CsRTMidiMessage()
	r = ExecScriptLine(NULL,wScript,FALSE,TRUE,p_line,jdummy,&jdummy,&idummy,&idummy);
	ScriptReceived = FALSE;
	MyDisposeHandle((Handle*) &p_line);
	if(Panic || EmergencyExit) return; // stop() will end the performance
	if(r != OK) {
		// An instruction not recognised, or incorrect: ExecScriptLine() returns ABORT, which must not stop the performance
		OSCInProblem(text,"(received by OSC %s) is not a correct script instruction",address);
		return;
		}
	{
		char shown[200];
		if(strcmp(name,"script") == 0) snprintf(shown,sizeof(shown),"Executing « %.150s » (OSC %s)",text,address);
		else snprintf(shown,sizeof(shown),"K%d = %d (OSC %s)",a,b,address);
		InteractionReceived(shown,strcmp(name,"script") != 0);
	}
	return;
	}


int OSCInputQuitTaken(void) {
	// Called by stop(): /bp/quit was received
	if(!OSCInQuit) return FALSE;
	OSCInQuit = FALSE;
	return TRUE;
	}


int OSCInputSpaceTaken(void) {
	// Called by CheckSpaceBar() while waiting for the space bar: /bp/space was received
	if(!OSCInSpace) return FALSE;
	OSCInSpace = FALSE;
	return TRUE;
	}


int OSCInputDispatching(void) {
	// TRUE while a message received by OSC is performed: InteractionReceived() then writes "(OSC ...)" in the text shown
	return OSCInDispatching;
	}


// ------------------------------- Replies of SuperCollider -------------------------------

void SCSynthDefUsed(const char* name) {
	// Called by SCRTNoteMessage() for each note sent to SuperCollider
	int i;
	for(i = 0; i < SCDefsUsed; i++) if(strcmp(SCDefUsed[i],name) == 0) return;
	if(SCDefsUsed >= SCRT_MAXDEFSUSED || (SCDefUsed[SCDefsUsed] = (char*) malloc(strlen(name) + 1)) == NULL) return;
	strcpy(SCDefUsed[SCDefsUsed++],name);
	return;
	}


void SCRepliesStart(void) {
	// Called by CsRTFlush() at the start of each performance
	SCStatusNext = 0;
	SCStatusFirst = 0;
	SCCPUWarned = 0;
	SCMaxAverageCPU = SCMaxPeakCPU = 0.;
	SCHighCPU = 0L;
	SCStatusAnswered = SCSaidNoAnswer = FALSE;
	return;
	}


void SCRepliesEnd(void) {
	// Called by CsRTEnd() at the end of each performance: what the server said
	int i;
	long total;
	if(!SuperColliderRT) return;
	{ // The last replies (e.g. errors of the last notes)
		static unsigned char buffer[OSCIN_MAXPACKET];
		struct sockaddr_in from;
		int n, count = 0;
		while(count++ < OSCIN_MAXPERPOLL && (n = CsRTReceive(buffer,sizeof(buffer),&from)) > 0) OSCInPacket(buffer,n,&from,TRUE);
	}
	if(SCStatusAnswered)
		BPPrintMessage(0,odInfo,"SuperCollider server: CPU load up to %.0f%% on average, %.0f%% at peak\n",SCMaxAverageCPU,SCMaxPeakCPU);
	total = SCFailOthers;
	for(i = 0; i < SCFailTexts; i++) total += SCFailCount[i];
	if(total > 0L) {
		BPPrintMessage(0,odError,"=> The SuperCollider server reported %ld error(s):\n",total);
		for(i = 0; i < SCFailTexts; i++) BPPrintMessage(0,odError,"   %s (%ld time(s))\n",SCFailText[i],SCFailCount[i]);
		if(SCFailOthers > 0L) BPPrintMessage(0,odError,"   and %ld other(s)\n",SCFailOthers);
		for(i = 0; i < SCFailTexts; i++) if(strstr(SCFailText[i],"SynthDef not found") != NULL) break;
		if(i < SCFailTexts && SCDefsUsed > 0) {
			char list[400];
			list[0] = '\0';
			for(i = 0; i < SCDefsUsed; i++) {
				if(i > 0) strncat(list,", ",sizeof(list) - strlen(list) - 1);
				strncat(list,SCDefUsed[i],sizeof(list) - strlen(list) - 1);
				}
			BPPrintMessage(0,odError,"   The notes used these SynthDefs, which the server must have loaded: %s\n",list);
			}
		}
	for(i = 0; i < SCFailTexts; i++) free(SCFailText[i]);
	SCFailTexts = 0;
	SCFailOthers = 0L;
	return;
	}


static void SCReply(const char* address,OSCArg* args,int nargs) {
	int i;
	char text[300];
	if(strcmp(address,"/fail") == 0) {
		// "/fail COMMAND ERROR..." e.g. "/fail /s_new SynthDef not found"
		text[0] = '\0';
		for(i = 0; i < nargs; i++) {
			if(args[i].type == 's' && args[i].string != NULL) {
				if(text[0] != '\0') strncat(text,(i == 1) ? ": " : " ",sizeof(text) - strlen(text) - 1);
				strncat(text,args[i].string,sizeof(text) - strlen(text) - 1);
				}
			else if(args[i].type == 'n') {
				char number[40];
				snprintf(number,sizeof(number)," %g",args[i].number);
				strncat(text,number,sizeof(text) - strlen(text) - 1);
				}
			}
		for(i = 0; i < SCFailTexts; i++) {
			if(strcmp(SCFailText[i],text) == 0) {
				SCFailCount[i]++;
				return;
				}
			}
		if(SCFailTexts >= SCRT_MAXFAILTEXTS) {
			SCFailOthers++;
			return;
			}
		if((SCFailText[SCFailTexts] = (char*) malloc(strlen(text) + 1)) == NULL) return;
		strcpy(SCFailText[SCFailTexts],text);
		SCFailCount[SCFailTexts++] = 1L;
		BPPrintMessage(0,odError,"=> SuperCollider: %s\n",text);
		return;
		}
	if(strcmp(address,"/status.reply") == 0) {
		// "/status.reply 1 UGENS SYNTHS GROUPS SYNTHDEFS AVERAGECPU PEAKCPU NOMINALRATE ACTUALRATE"
		double average, peak;
		SCStatusAnswered = TRUE;
		if(nargs < 7 || args[5].type != 'n' || args[6].type != 'n') return;
		average = args[5].number;
		peak = args[6].number;
		if(average > SCMaxAverageCPU) SCMaxAverageCPU = average;
		if(peak > SCMaxPeakCPU) SCMaxPeakCPU = peak;
		if(peak > SCRT_CPUWARNING) {
			UInt64 now = getClockTime();
			SCHighCPU++;
			if(SCCPUWarned == 0 || now > SCCPUWarned + SCRT_CPUWARNINGINTERVAL) {
				SCCPUWarned = now;
				BPPrintMessage(0,odWarning,"=> The SuperCollider server is overloaded: CPU %.0f%% at peak, %.0f%% on average, %d synths playing\n",
					peak,average,(args[2].type == 'n') ? (int) args[2].number : 0);
				}
			}
		return;
		}
	// Other replies (/done, /synced, /n_go...) are not used
	return;
	}
