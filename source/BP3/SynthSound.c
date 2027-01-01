/* SynthSound.c (BP3) */

/*  This file is a part of Bol Processor 3
    Copyright (c) 1981-2026 by Bernard Bel and contributors
    All rights reserved.
    
    Redistribution and use in source and binary forms, with or without
    modification, are permitted provided that the following conditions are met:
    
       Redistributions of source code must retain the above copyright notice, 
       this list of conditions and the following disclaimer.
    
       Redistributions in binary form must reproduce the above copyright notice,
       this list of conditions and the following disclaimer in the documentation
       and/or other materials provided with the distribution.
    
    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
    AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
    IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
    ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
    LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
    CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
    SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
    INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
    CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
    ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
    POSSIBILITY OF SUCH DAMAGE.
*/

// 2026-12-31 Sounds of synthesizers loaded before a performance in real-time MIDI (option "-sy FILE", line "-sy.NAME" on top of a grammar or data) - by Claude
// 2027-01-01 Several instruments, one per part. The file "-sy.NAME" is a setup written by the interface (synth.php):
//   // comments
//   Part 1 = Koto_2_DX7
//   Part 2 = Flute_DX7 channel 3
// Each instrument is a file "INSTRUMENT.txt" in the same folder, found on SyntHub (https://synthub.org, synthub.php):
//   // comments: name of the sound, author, licence...
//   F0 43 00 00 01 1B ... F7		one system exclusive message per line, in hexadecimal
// The messages are sent once, when the MIDI ports have been opened, to the outputs whose filter accepts this part, as the notes following _part(1) are.
// The channel (1 if missing) is written in the messages. Program changes on this channel are then not sent to these outputs, since they would replace the sound.
// A "-sy" file containing the messages themselves (former format, with a line "Channel = N") is also accepted: they are sent to all outputs.

#include "-BP3.h"
#include "-BP3decl.h"

#define SYNTHSOUNDMAX 32768	// Bytes of a sound
#define SYNTHMESSAGEMAX 400	// Bytes of a message (see the packet of SendSysExToOutputs())

typedef struct {
	int part;		// 1 to MAXPARTS, or 0 = all outputs
	int channel;	// 1 to 16
	char name[MAXNAME];
	unsigned char* data;	// All the messages, one after the other
	int size;
	int sent;
	} SynthSound;

static SynthSound Sound[MAXPARTS];
static int NumberSounds = 0;

static int SynthSoundError(const char* path,int line,const char* why) {
	if(line > 0) BPPrintMessage(0,odError,"=> Synthesizer « %s », line %d ignored: %s\n",path,line,why);
	else BPPrintMessage(0,odError,"=> Synthesizer « %s » is not loaded: %s\n",path,why);
	return(MISSED);
	}

static int SynthReadMessage(SynthSound* s,char* p) {
	// A line "F0 ... F7". Returns OK, or MISSED if incorrect
	int value,length = 0;
	char* end;
	while(*p != '\0') {
		value = isxdigit((unsigned char)*p) ? (int) strtol(p,&end,16) : -1;
		if(value < 0 || value > 255 || (*end != '\0' && !isspace((unsigned char)*end)) || s->size >= SYNTHSOUNDMAX || length >= SYNTHMESSAGEMAX
			|| (length == 0 && value != SystemExclusive) || (length > 0 && value > 127 && value != EndSysEx)) return(MISSED);
		s->data[s->size++] = (unsigned char) value;
		length++;
		for(p = end; isspace((unsigned char)*p); p++);
		if(value == EndSysEx) break;
		}
	return((*p == '\0' && length > 3 && s->data[s->size-1] == EndSysEx) ? OK : MISSED);
	}

static int SynthReadInstrument(const char* path,SynthSound* s) {
	// An incorrect file is reported and ignored: the performance goes on without it
	FILE* f;
	char line[4 * SYNTHMESSAGEMAX];
	int number,value,result = OK;
	char* p;
	size_t size;
	s->data = NULL;
	s->size = 0;
	s->sent = FALSE;
	if((f = fopen(path,"r")) == NULL) return(SynthSoundError(path,0,"this file can't be opened"));
	if((s->data = (unsigned char*) malloc(SYNTHSOUNDMAX)) == NULL) {
		fclose(f);
		return(SynthSoundError(path,0,"not enough memory"));
		}
	for(number = 1; result == OK && fgets(line,sizeof(line),f) != NULL; number++) {
		size = strlen(line);
		for(p = line; isspace((unsigned char)*p); p++);
		if(size == sizeof(line) - 1 && line[size-1] != '\n') result = MISSED;
		else if(*p == '\0' || (p[0] == '/' && p[1] == '/')) continue;
		else if(sscanf(p,"Channel = %d",&value) == 1) {
			if(s->channel < 1 && value > 0 && value < 17) s->channel = value;
			}
		else result = SynthReadMessage(s,p);
		}
	fclose(f);
	if(result == OK && s->size > 0) {
		if(s->channel < 1) s->channel = 1;
		return(OK);
		}
	free(s->data);
	s->data = NULL;
	if(result == OK) return(SynthSoundError(path,0,"it contains no message"));
	snprintf(line,sizeof(line),"line %d should be a system exclusive message in hexadecimal (F0 ... F7, 400 bytes at most)",number - 1);
	return(SynthSoundError(path,0,line));
	}

static void SynthSetChannel(SynthSound* s) {
	// Yamaha DX7 (F0 43 0n) and Roland D-50 (F0 41 0n 14): the third byte, which is not part of the checksum, is the channel
	int i;
	for(i = 0; i + 3 < s->size; i++) {
		if(s->data[i] != SystemExclusive) continue;
		if((s->data[i+1] == 0x43 && s->data[i+2] < 16) || (s->data[i+1] == 0x41 && s->data[i+2] < 16 && s->data[i+3] == 0x14)) s->data[i+2] = (unsigned char)(s->channel - 1);
		}
	return;
	}

static int SynthReadPart(const char* path,int number,char* p) {
	// Line "Part N = INSTRUMENT [channel C]"
	char name[200],word[20],*q,file[1024];
	int i,part,channel,n,length,end;
	SynthSound* s;
	channel = 1;
	n = end = 0;
	if(sscanf(p,"%*[Pp]art %d = %199s%n",&part,name,&length) != 2) return(SynthSoundError(path,number,"it should be “Part 1 = INSTRUMENT” or “Part 1 = INSTRUMENT channel 2”"));
	p += length;
	while(isspace((unsigned char)*p)) p++;
	if(*p != '\0' && p[0] != '/' && (sscanf(p,"%19s %d %n",word,&channel,&end) != 2 || end == 0 || (strcmp(word,"channel") != 0 && strcmp(word,"Channel") != 0) || (p[end] != '\0' && p[end] != '/')))
		return(SynthSoundError(path,number,"only “channel” and its number may follow the name of the instrument"));
	if(part < 1 || part > MAXPARTS) return(SynthSoundError(path,number,"the part should be 1 to 30"));
	if(channel < 1 || channel > 16) return(SynthSoundError(path,number,"the channel should be 1 to 16"));
	for(i = 0; i < NumberSounds; i++) if(Sound[i].part == part) return(SynthSoundError(path,number,"this part already has an instrument"));
	for(q = name; *q != '\0'; q++) if(!isalnum((unsigned char)*q) && *q != '_' && *q != '-')
		return(SynthSoundError(path,number,"the name of an instrument contains only letters, digits, “_” and “-”"));
	// The instrument is in the folder of this file
	for(n = (int) strlen(path); n > 0 && path[n-1] != '/' && path[n-1] != '\\'; n--);
	if(snprintf(file,sizeof(file),"%.*s%s.txt",n,path,name) >= (int) sizeof(file)) return(SynthSoundError(path,number,"its path is too long"));
	s = &Sound[NumberSounds];
	s->part = part;
	s->channel = channel;
	snprintf(s->name,sizeof(s->name),"%s",name);
	if(SynthReadInstrument(file,s) != OK) return(MISSED);
	SynthSetChannel(s);
	NumberSounds++;
	return(OK);
	}

int SynthSoundLoad(const char* path) {
	FILE* f;
	char line[4 * SYNTHMESSAGEMAX];
	int i,number,setup;
	char* p;
	for(i = 0; i < NumberSounds; i++) free(Sound[i].data);
	NumberSounds = 0;
	if((f = fopen(path,"r")) == NULL) return(SynthSoundError(path,0,"this file can't be opened"));
	setup = TRUE;
	for(number = 1; fgets(line,sizeof(line),f) != NULL; number++) {
		for(p = line; isspace((unsigned char)*p); p++);
		if(*p == '\0' || (p[0] == '/' && p[1] == '/')) continue;
		if(strncmp(p,"Channel",7) == 0 || (isxdigit((unsigned char)p[0]) && isxdigit((unsigned char)p[1]) && isspace((unsigned char)p[2]))) {
			setup = (NumberSounds > 0);
			if(setup) SynthSoundError(path,number,"the messages of an instrument should be in a file of their own");
			else break;
			}
		else SynthReadPart(path,number,p);
		}
	fclose(f);
	if(setup) {
		if(NumberSounds > 0) return(OK);
		BPPrintMessage(0,odWarning,"👉 « %s » gives no instrument to the synthesizer\n",path);
		return(MISSED);
		}
	// Former format: the file is an instrument
	Sound[0].part = Sound[0].channel = 0;
	strcpy(Sound[0].name,"");
	if(SynthReadInstrument(path,&Sound[0]) != OK) return(MISSED);
	NumberSounds = 1;
	return(OK);
	}

int SynthSoundSend(void) {
	// Called once the MIDI ports are opened. A MIDI cable carries 3 bytes per millisecond, and older synthesizers need some time after each message.
	// The sounds were chosen by the user, so they are sent whatever the filter of the output says about system exclusive messages
	int i,j,k,start,n,total = 0;
	char names[MAXPORTS * 20 + MAXNAME];
	SynthSound* s;
	for(j = 0; j < NumberSounds; j++) {
		s = &Sound[j];
		if(s->data == NULL || s->sent) continue;
		for(i = start = n = 0; i < s->size; i++) {
			if(s->data[i] != EndSysEx) continue;
			n = SendSysExToPart(&s->data[start],i - start + 1,s->part);
			if(n == 0) break;
			mysleep(1000L * ((i - start + 1) / 3 + 40));
			start = i + 1;
			}
		if(n == 0) {
			if(s->part == 0) BPPrintMessage(0,odWarning,"=> The sound of the synthesizer was not sent, because no MIDI output is connected\n");
			else BPPrintMessage(0,odWarning,"=> Part %d: « %s » was not sent, because no connected MIDI output accepts this part (see its FILTER)\n",s->part,s->name);
			continue;
			}
		s->sent = TRUE;
		total++;
		if(s->part == 0) {
			BPPrintMessage(0,odInfo,"🎹 The sound of the synthesizer has been sent to the MIDI output\n");
			continue;
			}
		strcpy(names,"");
		for(k = 0; k < MaxOutputPorts && k < MAXPORTS; k++) {
			if(!SysExGoesToPart(k,s->part) || strlen(names) + strlen(MIDIoutputname[k]) + 12 > sizeof(names)) continue;
			if(names[0] != '\0') strcat(names,", ");
			strcat(names,"« ");
			strcat(names,MIDIoutputname[k]);
			strcat(names," »");
			}
		BPPrintMessage(0,odInfo,"🎹 Part %d: « %s » has been sent to MIDI output %s, channel %d\n",s->part,s->name,names,s->channel);
		// Two sounds for the same channel of the same synthesizer: the last one replaces the other
		for(i = 0; i < j; i++) {
			if(!Sound[i].sent || Sound[i].channel != s->channel || Sound[i].data[1] != s->data[1]) continue;
			for(k = 0; k < MaxOutputPorts && k < MAXPORTS; k++) if(SysExGoesToPart(k,s->part) && SysExGoesToPart(k,Sound[i].part)) break;
			if(k < MaxOutputPorts && k < MAXPORTS)
				BPPrintMessage(0,odWarning,"👉 MIDI output « %s » received both parts %d and %d on channel %d: « %s » has replaced « %s ». Give each part its own output (see FILTER)\n",MIDIoutputname[k],Sound[i].part,s->part,s->channel,s->name,Sound[i].name);
			}
		}
	if(total == 0) return(MISSED);
	mysleep(200000L); // The synthesizers get ready
	return(OK);
	}

int SynthSoundKeepsProgram(int index,int channel) {
	// TRUE if a program change on this channel (0 to 15) should not be sent to this output, since it would replace the sound (sendMIDIEvent())
	static int told = FALSE;
	int i;
	if(index >= MAXPORTS) return(FALSE);
	for(i = 0; i < NumberSounds; i++) {
		if(!Sound[i].sent || channel + 1 != Sound[i].channel || !SysExGoesToPart(index,Sound[i].part)) continue;
		if(!told) {
			told = TRUE;
			BPPrintMessage(0,odInfo,"👉 Program changes on channel %d are not sent to « %s », because they would replace the sound of the synthesizer\n",channel + 1,MIDIoutputname[index]);
			}
		return(TRUE);
		}
	return(FALSE);
	}
