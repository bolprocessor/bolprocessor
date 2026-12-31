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

// 2026-12-31 Sound of a synthesizer loaded before a performance in real-time MIDI (option "-sy FILE", line "-sy.NAME" on top of a grammar or data) - by Claude
//
// The file is written by the interface (synthub.php) with a sound found on SyntHub (https://synthub.org). It is a text:
//   // comments: name of the sound, author, licence...
//   Channel = 1
//   F0 43 00 00 01 1B ... F7		one system exclusive message per line, in hexadecimal
// The messages are sent once, when the MIDI ports have been opened. Program changes on this channel are then not sent, since they would replace the sound.

#include "-BP3.h"
#include "-BP3decl.h"

#define SYNTHSOUNDMAX 32768	// Bytes of a sound
#define SYNTHMESSAGEMAX 400	// Bytes of a message (see the packet of SendSysExToOutputs())

static unsigned char* SynthSoundData = NULL;	// All the messages, one after the other
static int SynthSoundSize = 0;
static int SynthSoundChannel = 0;	// 1 to 16, or 0 if unknown
static int SynthSoundSent = FALSE;

static int SynthSoundError(const char* path,int line,const char* why) {
	if(line > 0) BPPrintMessage(0,odError,"=> The synthesizer sound « %s » is not loaded. Line %d: %s\n",path,line,why);
	else BPPrintMessage(0,odError,"=> The synthesizer sound « %s » is not loaded: %s\n",path,why);
	free(SynthSoundData);
	SynthSoundData = NULL;
	SynthSoundSize = 0;
	return(MISSED);
	}

int SynthSoundLoad(const char* path) {
	// An incorrect file is reported and ignored: the performance goes on without it
	FILE* f;
	char line[4 * SYNTHMESSAGEMAX];
	int number,length,value;
	char *p,*end;
	size_t size;
	if((f = fopen(path,"r")) == NULL) return(SynthSoundError(path,0,"this file can't be opened"));
	free(SynthSoundData);
	SynthSoundSize = SynthSoundChannel = 0;
	if((SynthSoundData = (unsigned char*) malloc(SYNTHSOUNDMAX)) == NULL) {
		fclose(f);
		return(SynthSoundError(path,0,"not enough memory"));
		}
	for(number = 1; fgets(line,sizeof(line),f) != NULL; number++) {
		size = strlen(line);
		if(size == sizeof(line) - 1 && line[size-1] != '\n') {
			fclose(f);
			return(SynthSoundError(path,number,"it is too long"));
			}
		for(p = line; isspace((unsigned char)*p); p++);
		if(*p == '\0' || (p[0] == '/' && p[1] == '/')) continue;
		if(sscanf(p,"Channel = %d",&value) == 1) {
			if(value < 1 || value > 16) {
				fclose(f);
				return(SynthSoundError(path,number,"the channel should be 1 to 16"));
				}
			SynthSoundChannel = value;
			continue;
			}
		length = 0;
		while(*p != '\0') {
			value = isxdigit((unsigned char)*p) ? (int) strtol(p,&end,16) : -1;
			if(value < 0 || value > 255 || (*end != '\0' && !isspace((unsigned char)*end)) || SynthSoundSize >= SYNTHSOUNDMAX || length >= SYNTHMESSAGEMAX
				|| (length == 0 && value != SystemExclusive) || (length > 0 && value > 127 && value != EndSysEx)) break;
			SynthSoundData[SynthSoundSize++] = (unsigned char) value;
			length++;
			for(p = end; isspace((unsigned char)*p); p++);
			if(value == EndSysEx) break;
			}
		if(*p != '\0' || length < 3 || SynthSoundData[SynthSoundSize-1] != EndSysEx) {
			fclose(f);
			return(SynthSoundError(path,number,"it should be a system exclusive message in hexadecimal (F0 ... F7, 400 bytes at most)"));
			}
		}
	fclose(f);
	if(SynthSoundSize == 0) return(SynthSoundError(path,0,"it contains no message"));
	return(OK);
	}

int SynthSoundSend(void) {
	// Called once the MIDI ports are opened. A MIDI cable carries 3 bytes per millisecond, and older synthesizers need some time after each message.
	// The sound was chosen by the user, so it is sent whatever the filter of the output says about system exclusive messages
	int i,start,n;
	if(SynthSoundData == NULL || SynthSoundSent) return(OK);
	for(i = start = n = 0; i < SynthSoundSize; i++) {
		if(SynthSoundData[i] != EndSysEx) continue;
		n = SendSysExToOutputs(&SynthSoundData[start],i - start + 1,FALSE);
		if(n == 0) break;
		mysleep(1000L * ((i - start + 1) / 3 + 40));
		start = i + 1;
		}
	if(n == 0) {
		BPPrintMessage(0,odWarning,"=> The sound of the synthesizer was not sent, because no MIDI output is connected\n");
		return(MISSED);
		}
	mysleep(200000L); // The synthesizer gets ready
	SynthSoundSent = TRUE;
	BPPrintMessage(0,odInfo,"🎹 The sound of the synthesizer has been sent to the MIDI output\n");
	return(OK);
	}

int SynthSoundKeepsProgram(int channel) {
	// TRUE if a program change on this channel (0 to 15) should not be sent, since it would replace the sound (sendMIDIEvent())
	static int told = FALSE;
	if(!SynthSoundSent || channel + 1 != SynthSoundChannel) return(FALSE);
	if(!told) {
		told = TRUE;
		BPPrintMessage(0,odInfo,"👉 Program changes on channel %d are not sent, because they would replace the sound of the synthesizer\n",SynthSoundChannel);
		}
	return(TRUE);
	}
