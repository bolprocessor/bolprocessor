// MIDIstuff.c (BP3) 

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

// Comments "// note N" in this file refer to the numbered notes of the technical description of this algorithm: https://bolprocessor.org/tech-analysis-of-microtonality/

#include "-BP3.h"
#include "-BP3decl.h"
// Comments "// note N (real-time Csound)" in this file refer to the numbered notes of the technical description of real-time Csound: https://bolprocessor.org/tech-analysis-of-real-time-csound/

int trace_midi_filter = 0;
int trace_driver = 0;

int read_midisetup() {
	char *itemType, *itemIndex, *itemNumber, *portName, *portComment, line[MAXLIN];
	char *key, *value;
	FILE *file;
	unsigned long long_value;
	int i, int_value, index;
	size_t len;
	int result = FALSE;
	MaxInputPorts = 0;
	MaxOutputPorts = 1;
	for(i = 0; i < MAXPORTS; i++) {
		strcpy(MIDIinputname[i],"");
		strcpy(MIDIoutputname[i],"");
		strcpy(OutputMIDIportComment[i],"");
		strcpy(InputMIDIportComment[i],"");
		MIDIoutput[i] = -1;  MIDIinput[i] = -1;
		#if defined(__linux__)
		MIDIoutputport[i] = MIDIinputport[i] = -1;
		#endif
		}
	file = my_fopen(0,Midiportfilename,"r");
	if(file != NULL) {
		BPPrintMessage(0,odInfo,"Reading MIDI port settings: %s\n",Midiportfilename);
		while(fgets(line, sizeof(line), file) != NULL) {
			remove_carriage_returns(line);
		//	BPPrintMessage(0,odInfo,"%s\n",line);
			itemType = strtok(line, "\t");
			itemIndex = strtok(NULL, "\t");
			itemNumber = strtok(NULL, "\t");
			portName = strtok(NULL, "\t");
			portComment = strtok(NULL, "\n");
			strip_newline(itemType);
			strip_newline(itemIndex);
			strip_newline(itemNumber);
			strip_newline(portName);
			strip_newline(portComment);
			index = atoi(itemIndex);
			if(index >= MAXPORTS) {
				BPPrintMessage(0,odError,"=> ERROR: Incorrect index %d on this line: %s\n",index,line);
				break;
				}
			if(!portName) portName = "";
			if(portName && strlen(portName) >= (MAXNAME - 1)) {
				BPPrintMessage(0,odError,"=> ERROR: Name is longer than %d on this line: %s\n",MAXNAME,line);
				break;
				}
		  //  BPPrintMessage(0,odInfo,"index = %d, itemType = %s, itemIndex = %s, itemNumber = %s, portName = %s, portComment = %s\n",index, itemType,itemIndex,itemNumber,portName,portComment);
			if(strcmp(itemType,"MIDIinput") == 0) {
				if(itemNumber && strlen(itemNumber) > 0) {
					MIDIinput[index] = atoi(itemNumber);
					#if defined(__linux__)
					MIDIinputport[index] = AlsaPortOf(itemNumber);
					#endif
					if(strlen(portName) > 0) strcpy(MIDIinputname[index],portName);
					else strcpy(MIDIinputname[index],"???");
					if(strlen(portComment) > 0) strcpy(InputMIDIportComment[index],portComment);
					else strcpy(InputMIDIportComment[index],"");
					if((index + 1) > MaxInputPorts) MaxInputPorts = index + 1;
					}
				else {
					MIDIinput[index] = -1;
			//		BPPrintMessage(0,odInfo,"MIDIinput[%d] = -1\n",index);
					}
				}	
			if(strcmp(itemType,"MIDIoutput") == 0) {
				if(itemNumber && strlen(itemNumber) > 0) {
					MIDIoutput[index] = atoi(itemNumber);
					#if defined(__linux__)
					MIDIoutputport[index] = AlsaPortOf(itemNumber);
					#endif
					if(strlen(portName) > 0) strcpy(MIDIoutputname[index],portName);
					else strcpy(MIDIoutputname[index],"???");
					if(strlen(portComment) > 0) strcpy(OutputMIDIportComment[index],portComment);
					else strcpy(OutputMIDIportComment[index],"");
					if((index + 1) > MaxOutputPorts) MaxOutputPorts = index + 1;
					result = OK; // We need at least one MIDI output port
					}
				else MIDIoutput[index] = -1;
				}
			if(strcmp(itemType,"MIDIacceptFilter") == 0) {
		//        BPPrintMessage(0,odInfo,"MIDIacceptFilter = %s\n",itemNumber);
				if(itemNumber && strlen(itemNumber) > 0) {
					long_value = 0L;
					for(i = 0; i < 18; i++) {
						if(itemNumber[i] != '0' && itemNumber[i] != '1') {
							BPPrintMessage(0,odError,"Non-binary digit found at location %d in filter: « %s »\nLine: %s\n",i,itemNumber,line);
							return FALSE;
							}
						long_value = (long_value * 2L) + (itemNumber[i] - '0');
						}
					MIDIacceptFilter[index] = long_value;
					GetInputFilterWord(index);
					}
				}
			if(strcmp(itemType,"MIDIpassFilter") == 0) {
				if(itemNumber && strlen(itemNumber) > 0) {
					long_value = 0L;
					for(i = 0; i < 18; i++) {
						if(itemNumber[i] != '0' && itemNumber[i] != '1') {
							BPPrintMessage(0,odError,"Non-binary digit found at location %d in filter: « %s »\nLine: %s\n",i,itemNumber,line);
							return FALSE;
							}
						long_value = (long_value * 2L) + (itemNumber[i] - '0');
						}
					MIDIpassFilter[index] = long_value;
				//	BPPrintMessage(0,odInfo,"Lu: MIDIpassFilter[%d] = %ld = %s\n",index,MIDIpassFilter[index],itemNumber);
					GetOutputFilterWord(index);
					}
				}
			if(strcmp(itemType,"MIDIchannelFilter") == 0) {
				if(itemNumber && strlen(itemNumber) > 0) {
					strcpy(MIDIchannelFilter[index],itemNumber);
				//	BPPrintMessage(0,odInfo,"@ Lu: MIDIchannelFilter[%d] = %s\n",index,MIDIchannelFilter[index]);
					}
				}
			if(strcmp(itemType,"MIDIpartFilter") == 0) {
				if(itemNumber && strlen(itemNumber) > 0) {
					strcpy(MIDIpartFilter[index],itemNumber);
			//		BPPrintMessage(0,odInfo,"Lu: MIDIpartFilter[%d] = %s\n",index,MIDIpartFilter[index]);
					}
				}
			if(strcmp(itemType,"MIDIoutFilter") == 0) {
			//  BPPrintMessage(0,odInfo,"MIDIoutFilter = %s\n",itemNumber);
				if(itemNumber && strlen(itemNumber) > 0) {
					strcpy(MIDIoutFilter[index],itemNumber);
			//		BPPrintMessage(0,odInfo,"Lu: MIDIoutFilter[%d] = %s\n",index,MIDIoutFilter[index]);
					}
				}
			}
		my_fclose(file);
		BPPrintMessage(0,odInfo,"🎹 Your real-time MIDI settings:\n");
		for(index = 0; index < MaxOutputPorts; index++) {
			if(strcmp(OutputMIDIportComment[index],"void") == 0) strcpy(line,"");
			else strcpy(line,OutputMIDIportComment[index]);
			BPPrintMessage(0,odInfo,"MIDI output = %s: « %s » - %s\n",MIDIPortNumber(FALSE,index),MIDIoutputname[index],line);
			}
		for(index = 0; index < MaxInputPorts; index++) {
			if(strcmp(InputMIDIportComment[index],"void") == 0) strcpy(line,"");
			else strcpy(line,InputMIDIportComment[index]);
			BPPrintMessage(0,odInfo,"MIDI input = %s: « %s » - %s\n",MIDIPortNumber(TRUE,index),MIDIinputname[index],line);
			}
		// BPPrintMessage(0,odInfo,"\n");
		}
	return(result);
	}

#if defined(__linux__)
int AlsaPortOf(char *number) {
	// 2026-12-03: "client:port" on Linux; an older setting with only the client gives -1 (first suitable port of the client)
	char *colon;
	colon = strchr(number,':');
	if(colon == NULL || colon[1] == '\0') return -1;
	return atoi(colon + 1);
	}
#endif

char *MIDIPortNumber(int input, int index) {
	// The number of an input or output as written in the MIDI settings: "client:port" on Linux if the port is known
	static char number[2][32];
	int i = input ? 1 : 0;
	snprintf(number[i],sizeof(number[i]),"%d",input ? MIDIinput[index] : MIDIoutput[index]);
	#if defined(__linux__)
	if(input && MIDIinputport[index] >= 0) snprintf(number[i],sizeof(number[i]),"%d:%d",MIDIinput[index],MIDIinputport[index]);
	if(!input && MIDIoutputport[index] >= 0) snprintf(number[i],sizeof(number[i]),"%d:%d",MIDIoutput[index],MIDIoutputport[index]);
	#endif
	return number[i];
	}

void strip_newline(char *str) {
	if(str) {
		size_t len = strlen(str);
		while(len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r')) {
			str[len - 1] = '\0';
			len--;
			}
		}
	}
	
void save_midisetup() {
	FILE* thefile;
	char* binaryString;
	int index;
	thefile = my_fopen(1,Midiportfilename,"w");
	if(thefile != NULL) {
		BPPrintMessage(0,odInfo,"\nMIDI settings saved to %s\n",Midiportfilename);
		for(index = 0; index < MaxOutputPorts; index++) {
			if(strlen(MIDIoutputname[index]) == 0) continue;
			if(strlen(OutputMIDIportComment[index]) == 0)
				strcpy(OutputMIDIportComment[index],"void");
			fprintf(thefile, "MIDIoutput\t%d\t%s\t%s\t%s\n",index,MIDIPortNumber(FALSE,index),MIDIoutputname[index],OutputMIDIportComment[index]);
		//	BPPrintMessage(0,odInfo,"Ecrit: MIDIoutput[%d] = %d\t%s\t%s\n",index,MIDIoutput[index],MIDIoutputname[index],OutputMIDIportComment[index]);
		//	BPPrintMessage(0,odInfo,"Ecrit: MIDIoutFilter[%d] = %s\n",index,MIDIoutFilter[index]);
			fprintf(thefile, "MIDIoutFilter\t%d\t%s\n",index,MIDIoutFilter[index]);
		//	BPPrintMessage(0,odInfo,"Ecrit: MIDIchannelFilter[%d] = %s\n",index,MIDIchannelFilter[index]);
			fprintf(thefile, "MIDIchannelFilter\t%d\t%s\n",index,MIDIchannelFilter[index]);
		//	BPPrintMessage(0,odInfo,"Ecrit: MIDIpartFilter[%d] = %s\n",index,MIDIpartFilter[index]);
			fprintf(thefile, "MIDIpartFilter\t%d\t%s\n",index,MIDIpartFilter[index]);
			}
		for(index = 0; index < MaxInputPorts; index++) {
			if(strlen(MIDIinputname[index]) == 0) continue;
			if(strlen(InputMIDIportComment[index]) == 0)
				strcpy(InputMIDIportComment[index],"void");
			fprintf(thefile, "MIDIinput\t%d\t%s\t%s\t%s\n",index,MIDIPortNumber(TRUE,index),MIDIinputname[index],InputMIDIportComment[index]);
			SetInputFilterWord(index);
			binaryString = longToBinary(18,(unsigned long)MIDIacceptFilter[index]);
			fprintf(thefile, "MIDIacceptFilter\t%d\t%s\n",index,binaryString);
			free(binaryString);
			SetOutputFilterWord(index);
			binaryString = longToBinary(18,(unsigned long)MIDIpassFilter[index]);
			fprintf(thefile, "MIDIpassFilter\t%d\t%s\n",index,binaryString);
			free(binaryString);
			}
		my_fclose(thefile);
		}
	}

char* longToBinary(int totalBits,unsigned long num) {
	char *binary = (char *)malloc(totalBits + 1); // Allocate memory for 18 bits plus null terminator
	unsigned long mask = 1UL << (totalBits - 1);
	for(int i = 0; i < totalBits; i++, mask >>= 1) {
		binary[i] = (num & mask) ? '1' : '0'; // Set each character in the array
		}
	binary[totalBits] = '\0'; // Null-terminate the string
	return binary; // Return the binary string
	}

int MIDIflush(int quick, int now) {
	UInt64 current_time,time_now;
	long i,j;
	int kcurrentinstance,i_scale,changed;
	long time;
	unsigned char midiData[4];
	int dataSize;
	int result,size,type;

	if(ChangedGrammar || ChangedSettings) return OK;
//	if(ChangedGrammar) return OK;
	result = OK;
	size = sizeof(MIDI_Event);
	current_time = getClockTime() - initTime;
/*	if(now) {
		dataSize = 3;
		i = 0;
		while(i < eventCount) {
			if((eventStack[i].time + TimeStopped) <= current_time) {
				midiData[0] = eventStack[i].status;
				type = eventStack[i].status & 0xF0;
				midiData[1] = eventStack[i].data1;
				midiData[2] = eventStack[i].data2;
				if(eventStack[i].type == NORMAL_EVENT) {
					kcurrentinstance =  eventStack[i].instance;
					i_scale = eventStack[i].scale;
					time = eventStack[i].time + TimeStopped;
					sendMIDIEvent(kcurrentinstance,i_scale,OUTmidi,0,midiData,dataSize,time);
					if(type == NoteOff) break;
					}
				}
			memmove(&eventStack[i], &eventStack[i + 1], (eventCount - i - 1) * size);
			}
		eventCount = 0L;
		TimeStopped = 0L;
		return result;
		} */
	if(Panic) eventCount = 0L;
	if((result = stop(0,"MIDIflush")) != OK) {
		eventCount = 0L;
		return result;
		}
	if(!quick && (result = MaybeWait(current_time)) != OK) return result;
	// BPPrintMessage(0,odInfo,"current_time = %ld, initTime = %ld\n",current_time,initTime);
	i = j = 0;
	while(i < eventCount) {
	//	BPPrintMessage(1,odInfo,"eventStack[%ld].time = %ld, event = %d %d %d, current_time = %ld\n",i,(long)eventStack[i].time, eventStack[i].status,eventStack[i].data1,eventStack[i].data2,current_time);
		if((result = MaybeWait(current_time)) != OK) return result; // We need it also here
		j++;
		if((LiveGrammar || LiveSettings) && j > 20) {
			j = 0;
			time_now = getClockTime();
			ChangedSettings = ReloadSettings();
			// 2026-12-03 A synchronised change is left waiting until the current item has been played (ProduceItems()).
			// Before, it was loaded here but never compiled: NewGrammarWaiting was reset at the next check - fixed by Claude
			switch(LiveGrammar ? LiveGrammarWaiting() : 0) {
				case 1:
					NewGrammarWaiting = ReloadGrammar();
					break;
				case 2:
					if(!SyncChange && TraceLive) BPPrintMessage(1,odInfo,"👉 A new grammar will be loaded once this item has been played\n");
					SyncChange = TRUE; // Announced
					break;
				}
			if(NewGrammarWaiting) {
				ChangedGrammar = TRUE;
				// 2026-12-03 If the new grammar does not compile, the previous one is compiled again and production restarts with it - fixed by Claude
				if((result = CompileLiveGrammar()) == ABORT || result == EXIT) return result;
				result = OK;
				NewGrammarWaiting = FALSE;
			//	BPPrintMessage(1,odInfo,"ok2\n");
				AllNotesOffAllChannels(FALSE);
				AllControlsOffAllChannels(FALSE);
				}
			if(ChangedGrammar || ChangedSettings) {
				eventCount = 0L;
				DMXCancel(); // 2026-12-29 Cues of the lights of items that will not be played
				TimeStopped = (getClockTime() - time_now); // Microseconds
				time_now = getClockTime() - initTime; // Microseconds
				LastTime = (time_now + TimeStopped) / 1000L; // Milliseconds
				Tcurr = LastTime / Time_res;
			//	BPPrintMessage(1,odInfo,"(MIDIflush) time_now = %ld ms, TimeStopped = %ld ms, LastTime = %d ms\n",(long)(time_now / 1000L),(long)(TimeStopped / 1000L),(long)LastTime);
				return OK;
				}
			}

		if((eventStack[i].time + TimeStopped) <= current_time) {
			midiData[0] = eventStack[i].status;
			type = eventStack[i].status & 0xF0;
			midiData[1] = eventStack[i].data1;
			midiData[2] = eventStack[i].data2;
			if(eventStack[i].type == TWO_BYTE_EVENT) {
				midiData[1] = 0; dataSize = 2;
			//	BPPrintMessage(0,odInfo,"@@@ data = %d %d\n",midiData[0],midiData[2]);
				}
			else {
				if(eventStack[i].type == NORMAL_EVENT) dataSize = 3;
				if(eventStack[i].type == RAW_EVENT) dataSize = 1;
				}
			if(eventStack[i].type == SYSEX_EVENT) SendSysExMessage((int)eventStack[i].data2); // 2026-12-30
			else if(eventStack[i].type != NULL_EVENT) {
				kcurrentinstance =  eventStack[i].instance;
				i_scale = eventStack[i].scale;
				time = eventStack[i].time + TimeStopped;
		//  	if(type == NoteOn || type == NoteOff) BPPrintMessage(0,odInfo,"§ type %d Note %d value %d time %ld\n",type,eventStack[i].data1,midiData[2],(long)time); 
		//		BPPrintMessage(1,odInfo,"§ %ld ms, %d %d %d, TimeStopped = %ld\n",(long)time/1000L,midiData[0],midiData[1],midiData[2],(long)TimeStopped/1000L); 
				sendMIDIEvent(kcurrentinstance,i_scale,OUTmidi,0,midiData,dataSize,time);
				}
			// Move remaining events forward
			memmove(&eventStack[i], &eventStack[i + 1], (eventCount - i - 1) * size);
			eventCount--;
			}
		else i++;
		}
	if(!quick && (result = MaybeWait(current_time)) != OK) return result;
	return OK;
	}


int WaitNextMIDIevent(long maxdelay) {
	// 2026-11-16: sleep until the date of the next event in the stack, between 1 and 'maxdelay' milliseconds.
	// A fixed sleep of 10 ms delayed events by up to 10 ms.
	long long current_time,delay,d;
	long i;
	current_time = (long long) (getClockTime() - initTime); // microseconds, as in MIDIflush()
	delay = 1000LL * maxdelay;
	for(i = 0; i < eventCount; i++) {
		d = (long long) eventStack[i].time + (long long) TimeStopped - current_time;
		if(d < delay) delay = d;
		}
	if(delay < 1000LL) delay = 1000LL;
	return WaitABit((long) (delay / 1000LL));
	}

int MaybeWait(unsigned long current_time) {
	unsigned long time,i;
	UInt64 time_now;
	int result,waited;
	if(FirstNoteOn) time = 0L;
	else time = current_time;
	if(MuteNotesOff && !CsoundRT) { // 2026-12-04 Key of "IN Mute ON" received (HandleInputEvent()): the notes sounding are turned off here, in the main thread (by CsRTSendDue() in real-time Csound, SuperCollider and OSC)
		MuteNotesOff = FALSE;
		AllNotesOffAllChannels(FALSE);
		}
	time_now = getClockTime(); // microseconds. 2026-12-30 Taken before check_stop_instructions(), whose duration was not counted: the notes following a wait came too early - fixed by Claude
	check_stop_instructions(time); // This may set StopPlay to TRUE
	waited = StopPlay || PausePlay;
	if(waited) PerformanceStopped = TRUE; // 2026-12-30 See WaitCanEnd()
	i = 0L;
	while(StopPlay || PausePlay) {
		// The proper input MIDI event will end this loop, setting StopPlay to FALSE
		// Or ‘Continue” will be clicked, setting PausePlay to FALSE
		if((result = stop(1,"Waiting loop")) != OK) {
			PerformanceStopped = FALSE;
			return result;
			}
		WaitABit(5); // milliseconds
		i++;
		if(i == 50L && ResetNotes && CapturePtr == NULL) {
			// 2026-11-16: only notes are turned off. Resetting the controllers (volume 90, effects 0, etc.) changed the sound when the performance continued - fixed by Claude
			AllNotesOffAllChannels(FALSE);
			}
		}
	if(waited) TimeStopped += (getClockTime() - time_now);
	PerformanceStopped = FALSE; // Only once TimeStopped is right
	if((TimeStopped / 10000L) != (Oldtimestopped / 10000L)) {
		if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"TimeStopped = %d ms\n",(int) TimeStopped / 1000L);
		}
	Oldtimestopped = TimeStopped;
	return OK;
	}


static void ReceivedKey(const char* what,int key,int chan) {
	// 2026-12-04 Tells the window of the performance that a message of the MIDI input was performed (see InteractionReceived() in ConsoleMain.c).
	// Called by the MIDI thread, hence local buffers - Claude
	char note[100],text[200];
	note[0] = '\0';
	PrintThisNote(0,key,chan,0,note);
	snprintf(text,sizeof(text),"%s (%s)",what,note);
	InteractionReceived(text,FALSE);
	return;
	}

int HandleInputEvent(const MIDIPacket* packet,MIDI_Event* e,int index) {
	int x0,x1,x2,filter,c,c0,c1,c2,channel,i,j,jj,r,idummy,eventfound,pressed;
	long jdummy;
	unsigned long time_now,thisscripttime;
	char **p_line;

	x0 = x1 = x2 = 0;
	r = OK; // 2026-12-04 Returned uninitialised for messages other than notes - fixed by Claude
	filter = x0 + x1 + x2;  // Will be used later

	STARTCHECK:
	if(packet == NULL) return OK;
	// if(!AcceptEvent(ByteToInt(packet->data[0]),index)) return OK;
	// This is redundant because acceptance has already be checked at the input
	if(packet->length > 0) {
		e->status = packet->data[0];  // Assuming data[0] is the status byte
	//	e->time = packet->timestamp;
		}
	else return OK;
	if(packet->length > 1)
		e->data1 = packet->data[1];  // Assuming data[1] is the first data byte
	else e->data1 = 0;  // No data available
	
	if(packet->length > 2)
		e->data2 = packet->data[2];  // Assuming data[2] is the second data byte
	else
		e->data2 = 0;  // No data available
	c0 = e->status;
	channel = (c0 % 16) + 1;
	c = c0 - channel + 1;
	// 2026-11-17: a Start, Continue or Stop message ends a wait instruction expecting it before it can control the performance (option StopPauseContinue).
	// Otherwise, with this option, Continue only reset StopPlay and the "wait for Continue" instruction stopped the performance again, while "wait for Stop" was never released - fixed by Claude
	if((c0 == Start || c0 == Continue || c0 == Stop) && StopWaiting(c0,'\0')) return(OK);
	if(Interactive) {
		if(StopPauseContinue && c0 == Stop) {
			StopPlay = TRUE;
			AllNotesOffAllChannels(FALSE); // 2026-11-16: controllers are not reset since a Continue message may follow - fixed by Claude
			if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"👉 Received Stop message\n");
			return(OK);
			}
		if(StopPauseContinue && c0 == Continue) {
			StopPlay = FALSE;
			if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"👉 Received Continue message\n");
			return(OK);
			}
		}
	switch(c0) {
		case Start:
		case Continue:
		case Stop: // No wait instruction was expecting this message
			return(OK);
			break;
		}
	if(packet->length > 1 && !ThreeByteChannelEvent(c)) {  // REVISE THIS!
		RunningStatus = 0;
		if(c0 < NoteOff) return(OK);
		if(c0 == SystemExclusive) {
			do {
				e->time = 0;
				e->type = RAW_EVENT;
				e->data2 = c0;
				c0 = e->data2;
				}
			while(c0 != EndSysEx && e->type != NULL_EVENT);
			e->time = 0;
			e->type = RAW_EVENT;
			e->data2 = c0;
			return(OK);
			}
		if(c0 == SongPosition) {
			for(i=0; i < 2; i++) {
				e->time = 0;
				e->type = RAW_EVENT;
				e->data2 = c0;
				c0 = e->data2;
				}
			e->time = 0;
			e->type = RAW_EVENT;
			e->data2 = c0;
			return(OK);
			}
		if(c0 == SongSelect) {
			e->time = 0;
			e->type = RAW_EVENT;
			e->data2 = c0;
			return(OK);
			}
		if(c == ProgramChange) {
			e->time = 0;
			e->type = TWO_BYTE_EVENT;
			return(OK);
			}
		if(c == ChannelPressure) {
			e->time = 0; 
			e->type = TWO_BYTE_EVENT;
			e->status = c;
			if(Jcontrol < 0) {
			/*	my_sprintf(Message,"Pressure = %ld channel %ld",(long)c1,
					(long)(c0 - c + 1));
				if(Interactive && ShowMessages) ShowMessage(TRUE,wMessage,Message); */
				if(Interactive) {
					(*p_Oldvalue)[c0-c].pressure = e->data1; // 2026-12-04 It was 'c1', not yet read at this point - fixed by Claude
					ChangedPressure[c0-c] = TRUE;
					}
				}
			return(OK);
			}
		e->time = 0;
		e->type = RAW_EVENT;
		e->data2 = c0;
		return(OK);
		}
	RunningStatus = c0;
	c1 = e->data1;
	c2 = e->data2;

INTERPRET:
	c = c0 - c0 % 16;
	if(filter && c2 != 0 && (x0 == 0 || x0 == c0) && (x1 == 0 || x1 == c1)
				&& (x2 == 0 || x2 == c2)) return(RESUME);

	if((Interactive || ScriptRecOn) && c == ChannelMode && c1 > 121) {
		strcpy(LineBuff,"");
		my_sprintf(Message,"%ld",(long)(c0 - c + 1));
		if(!ScriptExecOn) MystrcpyStringToTable(ScriptLine.arg,0,Message);
		switch(c1) {
			case 122:
				if(c2 == 0) {	// Local control off
					AppendScript(76); my_sprintf(LineBuff,"Local control off channel %ld",
						(long)(c0-c+1));
					break;
					}
				if(c2 == 127) {	// Local control on
					AppendScript(77); my_sprintf(LineBuff,"Local control on channel %ld",
						(long)(c0-c+1));
					break;
					}
				break;
			case 123: /* if(c2 == 0) AppendScript(78) */ break;	// All notes off
			case 124: if(c2 == 0) {	// Omni mode off
				AppendScript(79); my_sprintf(LineBuff,"Omni mode off channel %ld",(long)(c0-c+1));
				break;
				}
			case 125: if(c2 == 0) {	// Omni mode on
				AppendScript(80); my_sprintf(LineBuff,"Omni mode on channel %ld",(long)(c0-c+1));
				break;
				}
			case 127: if(c2 == 0) {	// Poly mode on
				AppendScript(82); my_sprintf(LineBuff,"Poly mode on channel %ld",(long)(c0-c+1));
				break;
				}
			case 126:	// Mono mode on, c2 channels
				my_sprintf(LineBuff,"Mono mode on (%ld channels) channel %ld",(long)c2,
					(long)(c0-c+1));
				my_sprintf(Message,"%ld",(long)(c0 - c + 1));
				if(!ScriptExecOn) MystrcpyStringToTable(ScriptLine.arg,1,Message);
				my_sprintf(Message,"%ld",(long)c2);
				if(!ScriptExecOn) MystrcpyStringToTable(ScriptLine.arg,0,Message);
				AppendScript(81);
				break;
			}
		if(LineBuff[0] != '\0' && ShowMessages) ShowMessage(TRUE,wMessage,LineBuff);
		return(OK);
		}
	if(Interactive || ScriptRecOn || ReadKeyBoardOn) {
		if(c == PitchBend) {
			if(Jcontrol == -1) {
			/*	my_sprintf(Message,"Pitchbend = %ld channel %ld",(long) c1 + 128L*c2,
					(long)(c0 - c + 1));
				if(ShowMessages) ShowMessage(TRUE,wMessage,Message); */
				if(Interactive) {
					(*p_Oldvalue)[c0-c].pitchbend = c1 + (128L * c2);
					ChangedPitchbend[c0-c] = TRUE;
					}
				}
			return(OK);
			}
		if(c == ControlChange) {
			// 2026-12-11 A controller assigned to a parameter ("IN Param Kx = controller #n channel c", "Control parameter") or to the tempo
			// takes precedence over its usual meaning: controllers #1 (modulation), #7 (volume), #10 (panoramic) and #64-69 (switches)
			// were handled below and never reached Ctrl_adjust(), so e.g. "IN Param K9 = controller #1 channel 1" had no effect - fixed by Claude
			if(Interactive && Ctrl_adjust(e,c0,c1,c2) == OK) return(OK);
			if(c1 == VolumeControl[c0-c+1]) {	// Volume
				if(Jcontrol == -1) {
			/*		my_sprintf(Message,"Volume = %ld channel %ld",(long)c2,
						(long)(c0 - c + 1));
					if(ShowMessages) ShowMessage(TRUE,wMessage,Message); */
					if(Interactive) {
						(*p_Oldvalue)[c0-c].volume = c2;
						ChangedVolume[c0-c] = TRUE;
						}
					}
				return(OK);
				}
			else
			if(c1 == PanoramicControl[c0-c+1]) {	// Panoramic
				if(Jcontrol == -1) {
			/*		my_sprintf(Message,"Panoramic = %ld channel %ld",(long)c2,
						(long)(c0 - c + 1));
					if(ShowMessages) ShowMessage(TRUE,wMessage,Message); */
					if(Interactive) {
						(*p_Oldvalue)[c0-c].panoramic = c2;
						ChangedPanoramic[c0-c] = TRUE;
						}
					}
				return(OK);
				}
			else
			if(c1 == 1) {	// Modulation MSB
				OldModulation = (long) 128L * c2;
			/*	my_sprintf(Message,"Modulation = %ld channel %ld",(long)OldModulation,
					(long)(c0 - c + 1));
				if(ShowMessages && Jcontrol == -1) ShowMessage(TRUE,wMessage,Message); */
				return(OK);
				}
			else
			if(c1 == 33) {	// Modulation LSB
				if(Jcontrol == -1) {
			/*		my_sprintf(Message,"Modulation = %ld channel %ld",(long)(c2+OldModulation),
						(long)(c0 - c + 1));
					if(ShowMessages) ShowMessage(TRUE,wMessage,Message); */
					if(Interactive) {
						(*p_Oldvalue)[c0-c].modulation = c2 + OldModulation;
						ChangedModulation[c0-c] = TRUE;
						}
					}
				return(OK);
				}
			else
			if(c1 >= 64 && c1 <= 69) {
				if(!ScriptExecOn) {
					my_sprintf(Message,"%ld",(long)(c0-c+1));
					MystrcpyStringToTable(ScriptLine.arg,1,Message);
					}
				if(c2 == 0) {
					my_sprintf(LineBuff,"Switch %ld OFF channel %ld",(long)c1,(long)(c0-c+1));
					my_sprintf(Message,"%ld",(long)c1);
					if(!ScriptExecOn) MystrcpyStringToTable(ScriptLine.arg,0,Message);
					AppendScript(87);
					}
				else {
					my_sprintf(LineBuff,"Switch %ld ON channel %ld",(long)c1,(long)(c0-c+1));
					my_sprintf(Message,"%ld",(long)c1);
					if(!ScriptExecOn) MystrcpyStringToTable(ScriptLine.arg,0,Message);
					AppendScript(86);
					}
			//	if(ShowMessages && Jcontrol == -1) ShowMessage(TRUE,wMessage,LineBuff);
				return(OK);
				}
			}
		}
	if(Interactive && (Ctrl_adjust(e,c0,c1,c2) == OK)) {
/*		if(e->type == NULL_EVENT) return(OK); // Suppressed 2024-06-19
		RunningStatus = 0;
		c0 = e->data2;
		goto STARTCHECK; */
		}
//	BPPrintMessage(0,odInfo,"Handling? c0 = %d, c1 = %d, c2 = %d, Interactive = %d\n",c0,c1,c2,Interactive);
	if(Interactive && (c2 > 0 || c == NoteOn)) {
		// 2026-12-04 A NoteOn of velocity 0 (release of a key) doesn't perform the tasks of an interaction file, otherwise a toggle was switched back at once.
		// It still releases a wait (INscript) - fixed by Claude
		pressed = (c2 > 0);
		// 2026-12-17 Pad of a group "IN Choose ..." (PadGroups.c)
		if(pressed && c == NoteOn && PadPressed(c1,channel)) return(OK);
		if(pressed && c == NoteOn && DMXPadPressed(c1,channel)) return(OK); // 2026-12-29 Blackout or cue of the lights (DMX.c)
		if(pressed && EndRepeatChan > 0 && c1 == EndRepeatKey && c0 == (NoteOn+EndRepeatChan-1)) {
			Nplay = 1; SynchroSignal = OFF;
			ShowMessage(TRUE,wMessage,"Stop repeating!");
			ReceivedKey("Stop repeating",c1,EndRepeatChan);
			return(ENDREPEAT);
			}
		else {
		if(pressed && MuteOnChan > 0 && c1 == MuteOnKey && c0 == (NoteOn+MuteOnChan-1)) {
			// 2026-12-04 Mute is now applied by sendMIDIEvent() and CsRTSendDue(), and MaybeWait() turns off the notes sounding (MuteNotesOff) - fixed by Claude
			if(!Mute) MuteNotesOff = TRUE;
			Mute = TRUE;
			if(TraceMIDIinteraction) BPPrintMessage(1,odInfo,"👉 Output muted (IN Mute ON)\n");
			ReceivedKey("Mute ON",c1,MuteOnChan);
			return(OK);
			}
		else {
		if(pressed && MuteOffChan > 0 && c1 == MuteOffKey && c0 == (NoteOn+MuteOffChan-1)) {
			Mute = FALSE;
			if(TraceMIDIinteraction) BPPrintMessage(1,odInfo,"👉 Output no longer muted (IN Mute OFF)\n");
			ReceivedKey("Mute OFF",c1,MuteOffChan);
			// HideWindow(Window[wInfo]);
			return(OK);
			}
		else {
		if(pressed && QuitChan > 0 && c1 == QuitKey && c0 == (NoteOn+QuitChan-1)) {
			SkipFlag = FALSE;
			// 2026-12-04 The callers of HandleInputEvent() ignore its result: stop() ends the performance as with the STOP button - fixed by Claude
			MIDIQuitRequested = TRUE;
			ReceivedKey("Quit",c1,QuitChan);
			return(ABORT);
			}
		else {
		// 2026-12-04 With "Synchronize start", each item waits for this key (SynchronizeStartWait()): the key goes to the waits below (Jinscript).
		// It returned QUICK, which the callers ignored - fixed by Claude
		if(pressed && PlayChan > 0 && c1 == PlayKey && c0 == (NoteOn+PlayChan-1) && Jinscript == 0) {
			SynchroSignal = PLAYNOW;
			ReceivedKey("Start play",c1,PlayChan);
			return(OK);
			}
		else {
		if(pressed && EverChan > 0 && c1 == EverKey && c0 == (NoteOn + EverChan - 1)) {
			SynchroSignal = PLAYFOREVER;
			ClearMessage();
			Print(wMessage,"Play forever! (");
			PrintThisNote(-1,EndRepeatKey,EndRepeatChan,wMessage,Message);
			Print(wMessage," will stop)");
			ReceivedKey("Play forever",c1,EverChan);
			return(OK);
			}
		else {
		if(pressed && RepeatChan > 0 && c1 == RepeatKey && c0 == (NoteOn + RepeatChan -1)) {
			Nplay = c2;
			SynchroSignal = OFF;
			{ char what[60]; snprintf(what,sizeof(what),"Repeat %d times",c2); ReceivedKey(what,c1,RepeatChan); }
			ClearMessage();
			my_sprintf(Message,"Playing %ld times... (",(long)Nplay);
			Print(wMessage,Message);
			PrintThisNote(-1,EndRepeatKey,EndRepeatChan,wMessage,Message);
			Print(wMessage," will stop)");
			return(OK);
			}
		else {
		if(pressed && AgainChan > 0 && c1 == AgainKey && c0 == (NoteOn+AgainChan-1)) {
			// 2026-12-04 The callers ignored AGAIN: the item being made is played once more (TakePlayAgain(), MakeSound()) - fixed by Claude
			PlayAgainRequested = TRUE;
			ReceivedKey("Play again",c1,AgainChan);
			return(OK);
			}
		else {
		if(pressed && DeriveFurtherChan > 0 && c1 == DeriveFurtherKey && c0 == (NoteOn+
				DeriveFurtherChan-1)) {
			DeriveFurther = 1 - DeriveFurther;
			ReceivedKey(DeriveFurther ? "Derive further ON" : "Derive further OFF",c1,DeriveFurtherChan);
			if(DeriveFurther)
				ShowMessage(TRUE,wMessage,"Derive further flag ON");
			else
				ShowMessage(TRUE,wMessage,"Derive further flag OFF");
			return(OK);
			}
		else {
			// 2026-12-04 "IN On NOTE channel C do INSTRUCTION": the instruction is executed by the main thread (OnKeyExecute(), called by stop())
			if(pressed && c == NoteOn) OnKeyReceived(c1,channel);
			if(Jinscript > 0) {
				if(CsoundRT) time_now = CsRTScriptTime(); // note 20 (real-time Csound)
				else if(FirstNoteOn) {
					if(TraceMIDIinteraction) BPPrintMessage(0,odError,"time_now = 0L in HandleInputEvent()\n");
					time_now = 0L;
					}
				else time_now = getClockTime() - initTime; // microseconds
			//	if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"@ Received NoteOn key = %d channel %d date %ld ms, checking %d script(s)\n",c1,channel,time_now / 1000L,Jinscript);
				// Find the next expected NoteOn
				for(j = 1; j <= Jinscript; j++) {
					if(((*p_INscript)[j]).chan == -1) { // This is a deactivated instruction
				//		if(j == Jinscript) Jinscript = 0; // No need to try later
						continue;
						}
					thisscripttime = ((*p_INscript)[j]).time + TimeStopped;
					// We won't verify that velocity (c2) is greater than zero, because a NoteOn with velocity zero can be used as a soundless instruction
					if(channel == ((*p_INscript)[j]).chan && c1 == ((*p_INscript)[j]).key && WaitCanEnd(j,time_now > thisscripttime)) {
						if(TraceMIDIinteraction) {
							BPPrintMessage(1,odInfo, "[%d] Good NoteOn key #%d, time = %ld ms, this script time = %ld ms\n", j, c1, time_now / 1000L, thisscripttime / 1000L);
							}
						// 2026-12-04 Shown in the window of the performance: the key of "IN Start play" with Synchronize start (instruction 97), or another wait - Claude
						ReceivedKey((((*p_INscript)[j]).scriptline == 97) ? "Start play" : "Wait ended",c1,channel);
						StopPlay = FALSE;
					//	Oldtimestopped = TimeStopped; // 2024-07-03
						// With real-time Csound, CsRTScripts() shifts the performance instead
						if(!CsoundRT) TimeStopped +=  1000 * MIDIsyncDelay; // Necessary to restore the timing of the next events
						if(TRUE || !Improvize) { // Not sure this is necessary  2024-08-30
							((*p_INscript)[j]).chan = -1; // This input event is now deactivated
							for(jj = 1; jj <= Jinscript; jj++) { //  Now we deactivate all input events at the same date
								if(((*p_INscript)[j]).time >= ((*p_INscript)[jj]).time && ((*p_INscript)[jj]).chan != -1) {
									((*p_INscript)[jj]).chan = -1;
									strcpy(Message,"");
									}
								}
							}
						return OK;
						}
					}
				}
			}}}}}}}}}
		if(ParamControlChan > 0) {
			for(i=1; i < MAXPARAMCTRL; i++) {
				// 2026-12-04 A NoteOn of velocity 0 is the release of the key: it set the parameter to 0 - fixed by Claude
				if(ParamChan[i] != -1 && ParamKey[i] == c1 && c2 > 0
									&& c0 == (NoteOn + ParamChan[i] - 1)) {
				// IN Param key "Kx" = velocity "note" channel "1..16"
					// 2026-12-04 Shown in the window of the performance (at most once every 2 seconds), no longer in the trace, without Notify(), which ran osascript for each value - fixed by Claude
					ParamValue[i] = c2;
					{ char note[100],text[200]; note[0] = '\0'; PrintThisNote(0,c1,ParamChan[i],0,note); snprintf(text,sizeof(text),"K%d = %d (velocity of %s)",i,c2,note); InteractionReceived(text,FALSE); }
					return(OK);
					}
				}
			}
		r = ChangeStatus(c0,c1,c2);
		}
	return(r);
	}

int WaitCanEnd(int j,int due) {
	// 2026-12-30 TRUE if an event received can end the wait #j. 'due' tells whether the date of this wait has been reached according to the clock.
	// While the performance is stopped, the clock goes on and TimeStopped is only updated at the end, so the waits of the following items, already
	// computed, looked due as well. The signal expected could then release the wait of the next item (depending on their places in the table)
	// with the one in progress: -gr.Alan played two turns in a row, the second one together with -gr.Beatrix.
	// Therefore only the waits that stopped the performance can end while it is stopped - fixed by Claude
	if(PerformanceStopped) return((*p_INscript)[j].waiting);
	return(due);
	}

static int EventBeforeWait(int j) {
	// 2026-12-30 TRUE if the wait #j must let events of the stack be sent first. When the previous item ended with a synchronisation signal such as
	// <<C0>>, the wait starting the next item, due at the same date, began before the signal had been sent: two consoles playing in turn
	// waited for each other forever (-gr.Alan and -gr.Beatrix). These events are:
	// - those of the previous items
	// - those stacked before the wait that end a note, or are a note without duration
	// The other notes dated as the wait are played after it, as before - by Claude
	long i,k;
	int type;
	unsigned long date = (*p_INscript)[j].time;
	MIDI_Event *p_e,*p_off;
	for(i = 0; i < eventCount; i++) {
		p_e = &eventStack[i];
		if(p_e->order >= (*p_INscript)[j].order || p_e->time < 0 || (unsigned long)p_e->time > date) continue;
		if(p_e->order < (*p_INscript)[j].itemorder) return(TRUE);
		if(p_e->type != NORMAL_EVENT) continue;
		type = p_e->status & 0xF0;
		if(type == NoteOff || (type == NoteOn && p_e->data2 == 0)) return(TRUE);
		if(type != NoteOn) continue;
		for(k = i + 1; k < eventCount; k++) {
			p_off = &eventStack[k];
			if(p_off->time != p_e->time || p_off->data1 != p_e->data1 || (p_off->status & 0x0F) != (p_e->status & 0x0F)) continue;
			type = p_off->status & 0xF0;
			if(type == NoteOff || (type == NoteOn && p_off->data2 == 0)) return(TRUE);
			}
		}
	return(FALSE);
	}

int check_stop_instructions(unsigned long time) {
	int j, instr, mssg;
	unsigned long thisscripttime;
	unsigned char midiData[4];
	char waits[400]; // Description of the waits, displayed by produce.php, see ShowWait()

	waits[0] = '\0';
	for(j=1; j <= Jinscript; j++) {
	//	BPPrintMessage(0,odInfo,"((*p_INscript)[%d]).chan = %d\n",j,((*p_INscript)[j]).chan);
		if(((*p_INscript)[j]).chan == -1) continue;
		instr = ((*p_INscript)[j]).scriptline;
		switch(instr) {
			case 46: break; // Wait for space
			case 47: break; // Wait forever
			case 97: break; // Wait for a note
			case 67: break; //  Start
			case 66: break; // wait for Continue
			case 128: break; // wait for Stop
			default: continue;
			break;
			}
		thisscripttime = ((*p_INscript)[j]).time + TimeStopped;
	//	if(TraceMIDIinteraction && ToldStop++ < 5) BPPrintMessage(1,odInfo,"Stop sound? at time %ld ms <= %ld ms as per instruction %d\n",(long)thisscripttime / 1000L,(long)time / 1000L,instr);
		if(thisscripttime > (time + 200)) continue;
		if(EventBeforeWait(j)) continue; // 2026-12-30
		(*p_INscript)[j].waiting = TRUE; // 2026-12-30 See WaitCanEnd()
		PerformanceStopped = TRUE;
		StopPlay = TRUE;
		if(time == 0L) initTime = (UInt64) getClockTime(); // Microseconds
		if(TraceMIDIinteraction) BPPrintMessage(1,odInfo,"Stopped sound at time %ld ms <= %ld ms as per instruction %d\n",(long)thisscripttime / 1000L,(long)time / 1000L,instr);
		switch(instr) {
			case 46: // Wait for Space
				WaitForSpace = TRUE;
				strcpy(Message, "Waiting for a spacebar hit");
				break;
			case 47: // Wait forever
				WaitForEver = TRUE;
				strcpy(Message, "Waiting forever");
				break;
			case 97: // Wait for note
				my_sprintf(Message,"Waiting for note #key %d channel %d at date %ld ms",((*p_INscript)[j]).key,((*p_INscript)[j]).chan,(long)thisscripttime / 1000L);
				break;
			case 67: // Wait for Start
				strcpy(Message, "Waiting for MIDI Start (250)"); break;
			case 66: // wait for Continue
				strcpy(Message, "Waiting for MIDI Continue (251)"); break;
			case 128: // wait for Stop
				strcpy(Message, "Waiting for MIDI Stop (252)"); break;
			default:
				strcpy(Message,"");
				break;
			}
		Notify(Message,0); // It should be 1 but the "OK" button is problematic on Windows
		strcpy(Message,"");
		DescribeWait(instr,((*p_INscript)[j]).key,((*p_INscript)[j]).chan,waits,sizeof(waits));
		}
	ShowWait(waits);
	for(j=1; j <= Joutscript; j++) {
		if(((*p_OUTscript)[j]).chan == -1) continue;
		instr = ((*p_OUTscript)[j]).scriptline;
		switch(instr) {
			case 17: break; // Hold
			case 190: mssg = Start; break; // MIDI Start
			case 191: mssg = Continue; break; // MIDI Continue
			case 192: mssg = Stop; break; // MIDI Stop
			default: continue;
			break;
			}
		thisscripttime = ((*p_OUTscript)[j]).time + TimeStopped;
	//	BPPrintMessage(0,odInfo,"thisscripttime = %ld, time = %ld\n",thisscripttime,time);
		if(thisscripttime > time) continue;
		TimeStopped += ((*p_OUTscript)[j]).duration; // For this reason duration is '0' with Start, Continue and Stop
		(*p_OUTscript)[j].chan = -1; // Now this script can be deleted
		if(instr == 17) {
			if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"Holding from time %ld ms during %ld ms as per instruction %d\n",(long)thisscripttime / 1000L,((*p_OUTscript)[j]).duration / 1000L,instr);
			my_sprintf(Message,"Holding during %ld ms",((*p_OUTscript)[j]).duration / 1000L);
			Notify(Message,0);
			strcpy(Message,"");
			}
		else {
			if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"Sending MIDI message %d date %ld ms as per instruction %d\n",mssg,(long)thisscripttime / 1000L,instr);
			midiData[0] = mssg;
			my_sprintf(Message,"Sending MIDI instruction (%d) at date %ld ms",mssg,(long)thisscripttime / 1000L);
			Notify(Message,0);
			strcpy(Message,"");
			sendMIDIEvent(-1,0,OUTmidi,0,midiData,1,thisscripttime);
			}
		}
	return OK;
	}

int Ctrl_adjust(MIDI_Event *p_e,int c0,int c1,int c2) {
	int speed_change,i,j,r,c11;
	long count = 12L,oldn,dt;
	r = DMXControllerInput(c0,c1,c2); // 2026-12-29 "IN Light sides = controller #C channel M" (DMX.c). The same controller may also act on instruments or parameters
	ControllerValueReceived(c0,c1,c2); // 2026-12-17 Remembered for the K parameters after a compilation (PadGroups.c)
	// 2026-12-12 "IN Volume instrument N = controller #C channel M", "IN Pan instrument N..." and "IN Reverb instrument N..." (real-time Csound, SuperCollider and OSC)
	if(InstrumentControlInput(c0,c1,c2) == OK) return OK;
//	if(TraceMIDIinteraction) BPPrintMessage(0,odError,"(controller %d) ParamControlChan = %d\n",c1,ParamControlChan);
	if(ParamControlChan > 0) {
		for(i=1; i < MAXPARAMCTRL; i++) {
			if(ParamChan[i] != -1
				&& ParamControl[i] == c1 && c0 == (ControlChange + ParamChan[i] - 1)) {
			// Control parameter _Kx_ from #_0..127_ channel _1..16_
				ParamControlChan = ParamChan[i];
				ParamValue[i] = c2;
				// 2026-12-04 Shown in the window of the performance (at most once every 2 seconds), no longer in the trace: Notify() ran osascript for each value of the controller (e.g. a pedal), in the MIDI thread - fixed by Claude
				{ char text[100]; snprintf(text,sizeof(text),"K%d = %d (controller #%d channel %d)",i,c2,c1,ParamChan[i]); InteractionReceived(text,TRUE); }
				return OK;
				}
			}
		}
	if(SpeedChan > 0 && c0 == ControlChange+SpeedChan-1 && c1 == SpeedCtrl) {
		// "IN set tempo controller #n channel C range R": the first value received is the reference of the current tempo,
		// then each change of 64 multiplies or divides the tempo by R (2 if R <= 1), see SetTempo().
		// 2026-12-04 The former loop read the following values of the event itself and never ended - fixed by Claude
		if(PedalOrigin == -1) {
			PedalOrigin = PedalPosition = c2;
			OldPclock = Pclock;
			OldQclock = Qclock;
			Nalpha = 100L;
			}
		else {
			PedalPosition = c2;
			SetTempo();
			Newstatus = TRUE;
			{ char text[100]; snprintf(text,sizeof(text),"Metronome %.1f beats/mn (controller #%d channel %d)",(Pclock > 0.) ? (60. * Qclock / Pclock) : 0.,c1,SpeedChan); InteractionReceived(text,TRUE); }
			}
		r = OK;
		}
	return(r);
	}


int ChangeStatus(int c0,int c1,int c2) {
	long newP,newQ;
	if(c2 == 0) return(OK); // 2026-12-04 Release of a key (NoteOn of velocity 0), see HandleInputEvent() - fixed by Claude
	if(ResetWeightChan > 0 && c1 == ResetWeightKey
			&& c0 == (NoteOn + ResetWeightChan - 1)) {
		ResetWeights = 1 - ResetWeights;
		if(ResetWeights) NeverResetWeights = FALSE;
		ReceivedKey(ResetWeights ? "Reset weights ON" : "Reset weights OFF",c1,ResetWeightChan);
		if(!Improvize) 
		my_sprintf(Message,"Reset weights: %s",Reality[ResetWeights]);
		ShowMessage(TRUE,wMessage,Message);
		}
	else {
		if(UseEachSubChan > 0 && SUBthere && c1 == UseEachSubKey
			&& c0 == (NoteOn + UseEachSubChan - 1)) {
			UseEachSub = 1 - UseEachSub;
			ReceivedKey(UseEachSub ? "Use each substitution ON" : "Use each substitution OFF",c1,UseEachSubChan);
			if(!Improvize) 
			my_sprintf(Message,"Play each substitution: %s",Reality[UseEachSub]);
			ShowMessage(TRUE,wMessage,Message);
			}
		else {
			if(SynchronizeStartChan > 0 && c1 == SynchronizeStartKey
				&& c0 == (NoteOn + SynchronizeStartChan - 1)) {
				SynchronizeStart = 1 - SynchronizeStart;
				if(TraceMIDIinteraction) BPPrintMessage(1,odInfo,"👉 Synchronize start: %s\n",SynchronizeStart ? "ON" : "OFF");
				ReceivedKey(SynchronizeStart ? "Synchronize start ON" : "Synchronize start OFF",c1,SynchronizeStartChan);
				if(!SynchronizeStart && PlayChan > 0) {
					// 2026-12-04 Turned off: the waits for the key of "IN Start play" already registered (SynchronizeStartWait()) are cancelled - fixed by Claude
					int jj,released = FALSE;
					for(jj = 1; jj <= Jinscript; jj++) {
						if((*p_INscript)[jj].chan == PlayChan && (*p_INscript)[jj].key == PlayKey && (*p_INscript)[jj].scriptline == 97) {
							(*p_INscript)[jj].chan = -1;
							released = TRUE;
							}
						}
					if(released) StopPlay = FALSE;
					}
				}
			else {
				if(c1 == SetTimeKey && SetTimeChan > 0
					&& Improvize && c2 > 0
						&& c0 == (NoteOn + SetTimeChan - 1)) {
					TimeMax = (long) c2 * 472;
					{ char what[60]; snprintf(what,sizeof(what),"Max computation time %.2f s",(double) TimeMax / 1000.); ReceivedKey(what,c1,SetTimeChan); }
					/* UseTimeLimit = */ LimCompute = LimTimeSet = TRUE;
					my_sprintf(Message,
						"Max computation time: %4.2f s.",(double) TimeMax/1000.);
					ShowMessage(TRUE,wMessage,Message);
					}
				else {
					if(StriatedChan > 0 && c1 == StriatedKey
								&& c0 == (NoteOn + StriatedChan - 1)) {
						Nature_of_time = 1 - Nature_of_time;
						ReceivedKey(Nature_of_time ? "Striated time" : "Smooth time",c1,StriatedChan);
						my_sprintf(Message,
							"Striated time: %s",Reality[Nature_of_time]);
						ShowMessage(TRUE,wMessage,Message);
						SetTempo();
						Newstatus = TRUE;
						}
					else {
						if(NoConstraintChan > 0 && c1 == NoConstraintKey
									&& c0 == (NoteOn + NoConstraintChan - 1)) {
							NoConstraint = 1 - NoConstraint;
							ReceivedKey(NoConstraint ? "Ignore constraints ON" : "Ignore constraints OFF",c1,NoConstraintChan);
							if(!Improvize) 
							my_sprintf(Message,
								"Ignore constraints: %s",Reality[NoConstraint]);
							ShowMessage(TRUE,wMessage,Message);
							Newstatus = TRUE;
							}
						else {
							if(TclockChan > 0 && c0 == (NoteOn + TclockChan - 1)
									&& ((c1 >= MinTclockKey && c1 <= MaxTclockKey)
									|| (c1 <= MinTclockKey && c1 >= MaxTclockKey))) {
								Pclock = 100L * MinPclock +
									(long) ((100L * (c1 - MinTclockKey) * (MaxPclock - MinPclock)) /
									(MaxTclockKey - MinTclockKey));
								Qclock = 100L * MinQclock +
									(long) ((100L * (c1 - MinTclockKey) * (MaxQclock - MinQclock)) /
									(MaxTclockKey - MinTclockKey));
								Simplify((double)INT_MAX,Pclock,Qclock,&Pclock,&Qclock);
								Nalpha = 100L;
								PedalOrigin = -1;
								SetTempo();
								{ char what[60]; snprintf(what,sizeof(what),"Metronome %.1f beats/mn",(Pclock > 0.) ? (60. * Qclock / Pclock) : 0.); ReceivedKey(what,c1,TclockChan); }
						/*		ShowWindow(Window[wMetronom]);
								BringToFront(Window[wMetronom]); */
								Newstatus = TRUE;
								}
							else {
								if(Improvize && SkipChan > 0 && c1 == SkipKey
											&& c0 == (NoteOn + SkipChan - 1)) {
									SkipFlag = TRUE;
									ReceivedKey("Skip next item",c1,SkipChan);
									ShowMessage(TRUE,wMessage,"Skip next item");
									}
								}
							}
						}
					}
				}
			}
		}
	return(OK);
	}


int SetInputFilterWord(int i) {
	if(EndSysExIn[i]) SysExIn[i] = TRUE;
	if(SysExIn[i]) EndSysExIn[i] = TRUE;
/*	if(StartTypeIn[i]) ContTypeIn[i] = TRUE;
	if(ContTypeIn[i]) StartTypeIn[i] = TRUE; */
	if(NoteOnIn[i]) NoteOffIn[i] = TRUE;
	if(NoteOffIn[i]) NoteOnIn[i] = TRUE;
	MIDIacceptFilter[i] =
		ResetIn[i] + 2L * (ActiveSenseIn[i] + 2L * (ContTypeIn[i] + 2L * (StartTypeIn[i] + 2L * (ClockTypeIn[i]
		+ 2L * (EndSysExIn[i] + 2L * (TuneTypeIn[i] + 2L * (SongSelIn[i] + 2L * (SongPosIn[i]
		+ 2L * (TimeCodeIn[i] + 2L * (SysExIn[i] + 2L * (PitchBendIn[i] + 2L * (ChannelPressureIn[i]
		+ 2L * (ProgramTypeIn[i] + 2L * (ControlTypeIn[i] + 2L * (KeyPressureIn[i] + 2L * (NoteOnIn[i]
		+ 2L * NoteOffIn[i]))))))))))))))));
	return(OK);
	}


int SetOutputFilterWord(int i) {
	if(SetInputFilterWord(i) != OK) return(ABORT);
	if(EndSysExPass[i]) SysExPass[i] = TRUE;
	if(SysExPass[i]) EndSysExPass[i] = TRUE;
/*	if(StartTypePass[i]) ContTypePass[i] = TRUE;
	if(ContTypePass[i]) StartTypePass[i] = TRUE; */
	if(NoteOnPass[i]) NoteOffPass[i] = TRUE;
	if(NoteOffPass[i]) NoteOnPass[i] = TRUE;
	MIDIpassFilter[i] =
		ResetPass[i] + 2L * (ActiveSensePass[i] + 2L * (ContTypePass[i] + 2L * (StartTypePass[i] + 2L * (ClockTypePass[i]
		+ 2L * (EndSysExPass[i] + 2L * (TuneTypePass[i] + 2L * (SongSelPass[i] + 2L * (SongPosPass[i]
		+ 2L * (TimeCodePass[i] + 2L * (SysExPass[i] + 2L * (PitchBendPass[i] + 2L * (ChannelPressurePass[i]
		+ 2L * (ProgramTypePass[i] + 2L * (ControlTypePass[i] + 2L * (KeyPressurePass[i] + 2L * (NoteOnPass[i]
		+ 2L * NoteOffPass[i]))))))))))))))));
	// To pass an event you should enable the driver to receive it...
	MIDIacceptFilter[i] = MIDIacceptFilter[i] | MIDIpassFilter[i];
	GetInputFilterWord(i);
//	BPPrintMessage(0,odInfo,"@@@ NoteOnPass = %d\n",NoteOnPass);
	return(OK);
	}


int GetInputFilterWord(int i) {
	long n = 1L;
	ResetIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	ActiveSenseIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	ContTypeIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	StartTypeIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	ClockTypeIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	EndSysExIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	TuneTypeIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	SongSelIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	SongPosIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	TimeCodeIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	SysExIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	PitchBendIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	ChannelPressureIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	ProgramTypeIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	ControlTypeIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	KeyPressureIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	NoteOnIn[i] = (MIDIacceptFilter[i] & n) != 0; n <<= 1;
	NoteOffIn[i] = (MIDIacceptFilter[i] & n) != 0; // Last use of n
/*	BPPrintMessage(0,odInfo,"@@@ MIDIacceptFilter[%d] = %ld\n",i,MIDIacceptFilter[i]);
	BPPrintMessage(0,odInfo,"@@@ NoteOnIn[%d] = %d\n",i,NoteOnIn[i]); */
	return(OK);
	}


int GetOutputFilterWord(int i) {
	long n = 1L;
 	ResetPass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	ActiveSensePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	ContTypePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	StartTypePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	ClockTypePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	EndSysExPass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	TuneTypePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	SongSelPass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	SongPosPass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	TimeCodePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	SysExPass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	PitchBendPass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	ChannelPressurePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	ProgramTypePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	ControlTypePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	KeyPressurePass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	NoteOnPass[i] = (MIDIpassFilter[i] & n) != 0; n <<= 1;
	NoteOffPass[i] = (MIDIpassFilter[i] & n) != 0; // Last use of n
/*	char* binaryStr = printBinary18(MIDIpassFilter[i],18);
	BPPrintMessage(0,odInfo,"MIDIpassFilter[%d] = %s = %ld\n",i,binaryStr,MIDIpassFilter[i]);
	BPPrintMessage(0,odInfo,"NoteOnPass[%d] = %d\n",i,NoteOnPass[i]);
	free(binaryStr); */
	return(OK);
	}

int ResetMIDIFilter(void) {
	int i;
	for(i= 0; i < MaxInputPorts; i++) {
		MIDIacceptFilter[i] = MIDIinputFilterstartup;
		MIDIpassFilter[i] = MIDIoutputFilterstartup;
		GetInputFilterWord(i);
		GetOutputFilterWord(i);
		SetOutputFilterWord(i);	// Verifies consistency
		}
	if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"MIDI filter has been reset\n");
	return(OK);
	}

char* printBinary18(long num, int n) { // Used for checking MIDI filters: display "num" as a binary number of n digits
	char* binaryString = malloc(n+1); // Allocate memory for 18 characters plus a null terminator
	if(binaryString == NULL) {
		fprintf(stderr, "Memory allocation failed\n");
		return NULL; // Return NULL if memory allocation fails
   		}
	unsigned long mask = 1UL << (n-1); // Start with the mask at the highest bit of the n bits
	for(int i = 0; i < n; i++) {
		binaryString[i] = (num & mask) ? '1' : '0'; // Set each character in the array
		mask >>= 1; // Shift the mask right
		}
	binaryString[n] = '\0'; // Null-terminate the string
	return binaryString; // Return the binary string
	}


int TwoByteEvent(int c) {
	int c0;
	if(c < NoteOff) return(NO);
	if(c == SongSelect) return(YES);
	c0 = c - c % 16;
	if(c0 == ProgramChange || c0 == ChannelPressure) return(YES);
	return(NO);
	}


int ThreeByteEvent(int c) {
	int c0;
	if(c < NoteOff) return(NO);
	if(c == SongPosition) return(YES);
	c0 = c - c % 16;
	if(ThreeByteChannelEvent(c0)) return(YES);
	return(NO);
	}


int ThreeByteChannelEvent(int c) {
	if(c < NoteOff) return(NO);
	if(c == ProgramChange || c == ChannelPressure) return(NO);
	if(c > PitchBend) return(NO);
	return(YES);
	}

int ChannelEvent(int c) {
	int c0;
	if(c < NoteOff) return(NO);
	c0 = c - c % 16;
	if(c0 < SystemExclusive) return(YES);
	return(NO);
	}

int AcceptEvent(int c, int i) {
	int c0;
	switch(c) {
		case SystemExclusive:
			if(SysExIn[i]) return(YES);
			break;
		case SongPosition:
			if(SongPosIn[i]) return(YES);
			break;
		case SongSelect:
			if(SongSelIn[i]) return(YES);
			break;
		case TuneRequest:
			if(TuneTypeIn[i]) return(YES);
			break;
		case EndSysEx:
			if(EndSysExIn[i]) return(YES);
			break;
		case TimingClock:
			if(ClockTypeIn[i]) return(YES);
			break;
		case Start:
		case Stop:
			if(StartTypeIn[i]) return(YES);
			break;
		case Continue:
			if(ContTypeIn[i]) return(YES);
			break;
		case ActiveSensing:
			if(ActiveSenseIn[i]) return(YES);
			break;
		case SystemReset:
			if(ResetIn[i]) return(YES);
			break;
		}
	c0 = c - (c % 16);
	switch(c0) {
		case NoteOff:
			if(NoteOffIn[i]) return(YES);
			break;
		case NoteOn:
			if(NoteOnIn[i]) return(YES);
			break;
		case KeyPressure:
			if(KeyPressureIn[i]) return(YES);
			break;
		case ControlChange:
			if(ControlTypeIn[i]) return(YES);
			break;
		case ProgramChange:
			if(ProgramTypeIn[i]) return(YES);
			break;
		case ChannelPressure:
			if(ChannelPressureIn[i]) return(YES);
			break;
		case PitchBend:
			if(PitchBendIn[i]) return(YES);
			break;
		}
	return(NO);
	}


int PassInEvent(int c, int i) {
	int c0;
	switch(c) {
		case SystemExclusive:
			if(SysExPass[i]) return(YES);
			break;
		case SongPosition:
			if(SongPosPass[i]) return(YES);
			break;
		case SongSelect:
			if(SongSelPass[i]) return(YES);
			break;
		case TuneRequest:
			if(TuneTypePass[i]) return(YES);
			break;
		case EndSysEx:
			if(EndSysExPass[i]) return(YES);
			break;
		case TimingClock:
			if(ClockTypePass[i]) return(YES);
			break;
		case Start:
		case Stop:
			if(StartTypePass[i]) return(YES);
			break;
		case Continue:
			if(ContTypePass[i]) return(YES);
			break;
		case ActiveSensing:
			if(ActiveSensePass[i]) return(YES);
			break;
		case SystemReset:
			if(ResetPass[i]) return(YES);
			break;
		}
	c0 = c - (c % 16);
	switch(c0) {
		case NoteOff:
			if(NoteOffPass[i]) return(YES);
			break;
		case NoteOn:
			if(NoteOnPass[i]) return(YES);
			break;
		case KeyPressure:
			if(KeyPressurePass[i]) return(YES);
			break;
		case ControlChange:
			if(ControlTypePass[i]) return(YES);
			break;
		case ProgramChange:
			if(ProgramTypePass[i]) return(YES);
			break;
		case ChannelPressure:
			if(ChannelPressurePass[i]) return(YES);
			break;
		case PitchBend:
			if(PitchBendPass[i]) return(YES);
			break;
		}
	return(NO);
	}


int PassOutEvent(int c, int i) {
	int c0;
	switch(c) {
		case SystemExclusive:
			if(MIDIoutFilter[i][7] == '0') return(NO);
			break;
		case SongPosition:
			if(MIDIoutFilter[i][9] == '0') return(NO);
			break;
		case SongSelect:
			if(MIDIoutFilter[i][10] == '0') return(NO);
			break;
		case TuneRequest:
			if(MIDIoutFilter[i][11] == '0') return(NO);
			break;
		case EndSysEx:
			if(MIDIoutFilter[i][12] == '0') return(NO);
			break;
		case TimingClock:
			if(MIDIoutFilter[i][13] == '0') return(NO);
			break;
		case Start:
			if(MIDIoutFilter[i][14] == '0') return(NO);
			break;
		case Continue:
			if(MIDIoutFilter[i][15] == '0') return(NO);
			break;
		case Stop:
			if(MIDIoutFilter[i][14] == '0') return(NO);
			break;
		case ActiveSensing:
			if(MIDIoutFilter[i][16] == '0') return(NO);
			break;
		case SystemReset:
			if(MIDIoutFilter[i][17] == '0') return(NO);
			break;
		}
	c0 = c - (c % 16);
	switch(c0) {
		case NoteOff:
			if(MIDIoutFilter[i][0] == '0') return(NO);
			break;
		case NoteOn:
			if(MIDIoutFilter[i][1] == '0') return(NO);
			break;
		case KeyPressure:
			if(MIDIoutFilter[i][2] == '0') return(NO);
			break;
		case ControlChange:
			if(MIDIoutFilter[i][3] == '0') return(NO);
			break;
		case ProgramChange:
			if(MIDIoutFilter[i][4] == '0') return(NO);
			break;
		case ChannelPressure:
			if(MIDIoutFilter[i][5] == '0') return(NO);
			break;
		case PitchBend:
			if(MIDIoutFilter[i][6] == '0') return(NO);
			break;
		}
	return(YES);
	}

// 2026-12-30 "MIDI decimal send" and "MIDI hexa send" (_script() and INIT:). SendMIDIstream() was empty and returned MISSED, which stopped the item
// without a message - fixed by Claude

#define MAXSTREAM 256	// Bytes of a stream
#define MAXSYSEX 128	// Different SysEx messages sent in a run (data2 of their events is a byte)

static unsigned char* SysExMessage[MAXSYSEX];	// Kept until the console quits, since the same script may be played again
static int SysExLength[MAXSYSEX];
static int SysExCount = 0;

static int StreamError(const char* why,const char* line) {
	BPPrintMessage(0,odError,"=> MIDI data « %s » can't be sent: %s\n",line,why);
	return(MISSED);
	}

static int StreamBytes(const char* line,int hexa,unsigned char* data) {
	// Numbers separated by spaces or commas: 0 to 255, or pairs of hexadecimal digits (F0 7E, F07E or 0xF0). Returns their number, or -1
	int n,digits,value;
	const char* p = line;
	n = 0;
	while(TRUE) {
		while(isspace((unsigned char)*p) || *p == ',') p++;
		if(*p == '\0') break;
		if(hexa) {
			if(p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
			for(digits = 0; isxdigit((unsigned char)p[digits]); digits++);
			if(digits == 0 || (digits > 1 && digits % 2 != 0) || (p[digits] != '\0' && p[digits] != ',' && !isspace((unsigned char)p[digits]))) {
				StreamError("it should contain hexadecimal numbers from 00 to FF",line);
				return(-1);
				}
			while(digits > 0) {
				char pair[3] = {p[0],(digits > 1) ? p[1] : '\0','\0'};
				if(n >= MAXSTREAM) break;
				data[n++] = (unsigned char) strtol(pair,NULL,16);
				p += (digits > 1) ? 2 : 1;
				digits -= 2;
				}
			}
		else {
			for(digits = value = 0; isdigit((unsigned char)p[digits]) && digits < 4; digits++) value = 10 * value + p[digits] - '0';
			if(digits == 0 || value > 255 || (p[digits] != '\0' && p[digits] != ',' && !isspace((unsigned char)p[digits]))) {
				StreamError("it should contain numbers from 0 to 255",line);
				return(-1);
				}
			if(n < MAXSTREAM) data[n++] = (unsigned char) value;
			p += digits;
			}
		if(n >= MAXSTREAM) {
			StreamError("it is too long",line);
			return(-1);
			}
		}
	if(n == 0) StreamError("it is empty",line);
	return(n > 0 ? n : -1);
	}

static int SysExNumber(unsigned char* data,int length) {
	int i;
	for(i = 0; i < SysExCount; i++)
		if(SysExLength[i] == length && memcmp(SysExMessage[i],data,length) == 0) return(i);
	if(SysExCount >= MAXSYSEX || (SysExMessage[SysExCount] = (unsigned char*) malloc(length)) == NULL) return(-1);
	memcpy(SysExMessage[SysExCount],data,length);
	SysExLength[SysExCount] = length;
	return(SysExCount++);
	}

int SendSysExMessage(int i) {
	// Called by MIDIflush() at the date of the event
	static int told = FALSE;
	if(i < 0 || i >= SysExCount) return(MISSED);
	if(SendSysExToOutputs(SysExMessage[i],SysExLength[i],FILTERED_OUTPUTS) == 0 && !told) {
		told = TRUE;
		BPPrintMessage(0,odWarning,"=> A SysEx message was not sent, because the filter of the MIDI output does not accept « System exclusive »\n");
		}
	return(OK);
	}

int SendMIDIstream(int check,char** p_line,int hexa) {
	// Channel messages (running status accepted), SysEx F0 ... F7, and messages of one byte: F6, F8, FA, FB, FC, FE, FF.
	// They are checked when compiling ('check'), and sent at the date of the script. A MIDI file only receives the channel messages.
	static int told = FALSE;
	unsigned char data[MAXSTREAM];
	char line[MAXLIN+1];
	int i,j,n,status,size,number,rs,r;
	MIDI_Event e;

	if(p_line == NULL) return(MISSED);
	snprintf(line,sizeof(line),"%s",*p_line);
	for(i = strlen(line) - 1; i >= 0 && isspace((unsigned char)line[i]); i--) line[i] = '\0';
	if((n = StreamBytes(line,hexa,data)) < 0) return(MISSED);
	status = 0;
	for(i = 0; i < n; i += size) {
		memset(&e,0,sizeof(e));
		e.time = Tcurr;
		rs = 0;
		number = data[i];
		if(number == SystemExclusive) {
			for(j = i + 1; j < n && data[j] < 128; j++);
			if(j >= n || data[j] != EndSysEx) return(StreamError("a system exclusive message (240, F0) should end with 247 (F7), with numbers below 128 (80) between them",line));
			size = j - i + 1;
			status = 0;
			if(check) continue;
			if(!rtMIDI) goto NOTINFILE;
			if((number = SysExNumber(&data[i],size)) < 0) {
				BPPrintMessage(0,odError,"=> Too many different SysEx messages: « %s » is not sent\n",line);
				continue;
				}
			e.type = SYSEX_EVENT;
			e.status = SystemExclusive;
			e.data2 = number;
			}
		else if(number > SystemExclusive) {
			if(number == SongPosition || number == SongSelect || number == 241 || number == 244 || number == 245 || number == EndSysEx || number == 249 || number == 253)
				return(StreamError("messages 241 to 245, 247, 249 and 253 (F1 to F5, F7, F9 and FD) are not accepted",line));
			size = 1;
			if(number == TuneRequest) status = 0; // The others don't interrupt the running status
			if(check) continue;
			if(!rtMIDI) goto NOTINFILE;
			e.type = RAW_EVENT;
			e.status = number;
			}
		else {
			size = 0;
			if(number >= 128) {
				status = number;
				size = 1;
				}
			if(status == 0) return(StreamError("it should start with a status byte, from 128 to 255 (80 to FF)",line));
			j = i + size; // First data byte
			number = status & 0xF0;
			size += (number == ProgramChange || number == ChannelPressure) ? 1 : 2;
			if(i + size > n || data[j] > 127 || data[i+size-1] > 127) return(StreamError("a message is incomplete",line));
			if(check) continue;
			e.status = status;
			e.data2 = data[i+size-1];
			if(number == ProgramChange || number == ChannelPressure) e.type = TWO_BYTE_EVENT;
			else {
				e.type = NORMAL_EVENT;
				e.data1 = data[j];
				}
			}
		if((r = SendToDriver(0,0,0,Tcurr * Time_res,0,&rs,&e)) != OK) return(r);
		continue;
NOTINFILE:
		if(MIDIfileOn && !told) {
			told = TRUE;
			BPPrintMessage(0,odWarning,"👉 System messages of « MIDI decimal send » and « MIDI hexa send » are only sent in real-time MIDI, not written to MIDI files\n");
			}
		}
	return(OK);
	}


int MIDItoPrototype(int zerostart,int filter,int j,MIDIcode **p_b,long imax) {
	// Store MIDI codes to prototype j
	long im2,nbytes;
	MIDIcode **ptr1;
	Handle ptr;
	double preroll,postroll;

	im2 = 2L * imax;
	if((ptr1 = (MIDIcode**) GiveSpace((Size) im2 * sizeof(MIDIcode))) == NULL)
		return(ABORT);

	if(FormatMIDIstream(p_b,imax,ptr1,zerostart,im2,&nbytes,filter) != OK) return(MISSED);
	// BPPrintMessage(0,odInfo, "§§§ %s nbytes = %d, imax = %ld\n",*((*p_Bol)[j]),nbytes,imax);

	ptr = (Handle)(*pp_MIDIcode)[j];
	if(MyDisposeHandle(&ptr) != OK) return(ABORT);
	(*pp_MIDIcode)[j] = NULL;

	(*pp_MIDIcode)[j] = ptr1;

	GetPrePostRoll(j,&preroll,&postroll);
	if(nbytes > 0) {
		(*p_MIDIsize)[j] = nbytes;
		(*p_Type)[j] |= 1;
		(*p_Dur)[j] = ((*((*pp_MIDIcode)[j]))[nbytes-1].time);
		ptr1 = (*pp_MIDIcode)[j];
		MySetHandleSize((Handle*)&ptr1,(Size) nbytes * sizeof(MIDIcode));
		(*pp_MIDIcode)[j] = ptr1;
		PointMIDI = TRUE;
		if(PointToDuration(pp_MIDIcode,NULL,p_MIDIsize,j) != OK) return(ABORT);
		}
	else {
		PointMIDI = FALSE;
		(*p_MIDIsize)[j] = ZERO;
		(*p_Dur)[j] = ZERO;
		}
	return(OK);
	}


int FormatMIDIstream(MIDIcode **p_b,long imax,MIDIcode **p_c,int zerostart,
	long im2,long *p_nbytes,int filter) {
	long i,ii,time,t0,this_byte;
	int b,br,rc,which_control,value1,value2,foundNoteOn,status;

	// Make sure dates are increasing, starting from 0

	/* if(trace_midi_filter) {
		for(i=0; i < imax; i++) {
			BPPrintMessage(0,odInfo,"%d\n",(*p_b)[i].byte);
			}
		} */
	time = (*p_b)[0].time;
	if(zerostart) t0 = time;
	else t0 = ZERO;
	for(i=0; i < imax; i++) {
		(*p_c)[i].sequence = (*p_b)[i].sequence;
		if((*p_b)[i].time < time) (*p_b)[i].time = time - t0;
		else {
			time = (*p_b)[i].time;
			(*p_b)[i].time -= t0;
			}
		}
	ii = ZERO;
	i = -1; br = 0;

	// Restore missing status bytes
	// It's a headache!
	// It doesn't follow running status...
	// And it's probably useless because the MIDI sequences we import from the interface
	// and the ones produced by BP do not have running status.
	// The problem is ControlChange which is a 3-byte event only if C1 > 64, otherwise a 4-byte event

	// filter = FALSE;

	if(trace_midi_filter) BPPrintMessage(0,odInfo,"\n");

	foundNoteOn = FALSE;

	NEXTBYTE:
	if(ii >= im2) {
		BPPrintMessage(0,odError,"=> Err. FormatMIDIstream(). ii >= im2");
		return(MISSED);
		}
	i++; if(i >= imax) goto QUIT;
	b = ByteToInt((*p_b)[i].byte);
	time = (*p_b)[i].time;

	if(b == TimingClock) {
		// Only accept TimingClock if it is the only byte in the sequence
		if(imax > 1) goto NEXTBYTE; // 2026-09-15
		(*p_c)[ii].time = time;
		(*p_c)[ii].byte = b;
		(*p_c)[ii++].sequence = (*p_b)[i].sequence;
		goto NEXTBYTE;
		}
	if(b == SystemExclusive) {
		br = 0;
		while(((b = (*p_b)[i].byte) != EndSysEx) && i < imax - 1) {
		/*	(*p_c)[ii].time = time;
			(*p_c)[ii].byte = ByteToInt((*p_b)[i].byte);
			(*p_c)[ii++].sequence = (*p_b)[i].sequence;
			if(ii >= im2) {
				BPPrintMessage(0,odError,"=> Err. FormatMIDIstream(). ii >= im2");
				return(MISSED);
				} */
			i++;
			}
	/*	(*p_c)[ii].time = time;
		(*p_c)[ii].byte = EndSysEx;
		(*p_c)[ii++].sequence = 0; */
		goto NEXTBYTE;
		}

	if(!filter) {
		(*p_c)[ii].time = time;
		(*p_c)[ii].byte = b;
		(*p_c)[ii++].sequence = (*p_b)[i].sequence;
		goto NEXTBYTE;
		}

	if(b < NoteOff || br == PitchBend || br == ProgramChange || br == ChannelPressure) {
		if(br == 0) goto NEXTBYTE;	// happens in beginning
		(*p_c)[ii].time = time;
		this_byte = (*p_c)[ii].byte = br + rc;
		(*p_c)[ii++].sequence = 0;
		if(ii >= im2) {
			BPPrintMessage(0,odError,"=> Err. FormatMIDIstream(). ii >= im2");
			return(MISSED);
			}
		value1 = (*p_c)[ii].byte = ByteToInt((*p_b)[i].byte);
		(*p_c)[ii++].sequence = (*p_b)[i].sequence;
		if(ii >= im2) {
			BPPrintMessage(0,odError,"=> Err. FormatMIDIstream(). ii >= im2");
			return(MISSED);
			}
		if(br == ProgramChange || br == ChannelPressure) {
			if(trace_midi_filter) BPPrintMessage(0,odInfo,"ChannelPressure or ProgramChange channel %d value = %d i = %ld\n",(rc + 1),value1,(long)i);
			br = 0;
			goto NEXTBYTE;
			}
		i++; if(i >= imax) goto QUIT;
		(*p_c)[ii].time = time;
		value2 = (*p_c)[ii].byte = ByteToInt((*p_b)[i].byte);
		(*p_c)[ii++].sequence = (*p_b)[i].sequence;
		if(trace_midi_filter) BPPrintMessage(0,odInfo,"This byte %d value1 = %d value2 = %d i = %ld\n",this_byte,value1,value2,(long)i);
		if(br == PitchBend) br = 0; 
		goto NEXTBYTE;
		}
	if(b >= SystemExclusive) goto NEXTBYTE;
	rc = b % 16;
	b -= rc;
	if(b == ControlChange) {
		which_control = ByteToInt((*p_b)[i+1].byte);
		(*p_c)[ii].time = time;
		(*p_c)[ii].byte = b + rc;
		(*p_c)[ii++].sequence = (*p_b)[i].sequence;
		i++; if(i >= imax) goto QUIT;
		(*p_c)[ii].time = time;
		which_control = (*p_c)[ii].byte = ByteToInt((*p_b)[i].byte);
		(*p_c)[ii++].sequence = (*p_b)[i].sequence;
		i++; if(i >= imax) goto QUIT;
		(*p_c)[ii].time = time;
		(*p_c)[ii].byte = ByteToInt((*p_b)[i].byte);
		(*p_c)[ii++].sequence = (*p_b)[i].sequence;
		if(trace_midi_filter) BPPrintMessage(0,odInfo,"Param #%d channel %d value = %d i = %d\n",which_control,(rc + 1),(*p_b)[i].sequence,i);
		goto NEXTBYTE;
		}
		
	br = b; // The following bytes will be treated as following a running status
	if(ThreeByteChannelEvent(b) || b == ProgramChange || b == ChannelPressure || b == PitchBend) {
		goto NEXTBYTE;
		}
	br = 0;	// b doesn't have a value that may be taken for running status
	goto NEXTBYTE;

	QUIT:
	*p_nbytes = ii;

	if(trace_midi_filter) {
		for(i=0; i < ii; i++) {
			BPPrintMessage(0,odInfo,"%d %d (%ld)\n",(*p_c)[i].byte,(*p_c)[i].sequence,(long)(*p_c)[i].time);
			}
		}
	return(OK);
	}

int FindScale(int scale) {
	int i_scale,result;
	if(scale < 0) return(-1);
	if(scale == 0) i_scale = 0; // Use equal-tempered scale
	// ‘scale’ is not the index of the scale. It is the index of its name in StringConstant
	else for(i_scale = 1; i_scale <= NumberScales; i_scale++) {
		result = MyHandlecmp((*p_StringConstant)[scale],(*Scale)[i_scale].label);
		if(result == 0) break;
		}
	return i_scale;
	}

// note 6
int AssignUniqueChannel(int status, int note, int value, int i_scale, int pitch, Milliseconds time) {
	// time is only used for checking
	int test = FALSE;
	int ch,best;
	if(i_scale < 0) i_scale = 0;
	if(i_scale >= MAXCONVENTIONS) {
		BPPrintMessage(1,odError,"=> Error i_scale = %d, >= MAXCONVENTIONS (100)\n",i_scale);
		i_scale = 0;
		}
	if(status == NoteOn && value == 0) status = NoteOff;
	if(test) BPPrintMessage(1,odInfo,"\n#### \nNote %d, status = %d, pitch = %d, value = %d, pitch =  %d, time = %ld\n",note,status,pitch,value,pitch,(long)(time - MIDIsetUpTime));
	if(status == NoteOff) {
		for(ch = 1; ch < MAXCHAN; ch++) { // "ch = 1" is channel 2 of MIDI
			if(test) BPPrintMessage(0,odInfo,"@ NoteOff ch = %d  value = %d, MPEnote[ch] =%d, MPEold_note[ch] = %d, MPEscale[ch] = %d, MPEpitch[ch] == %d\n",ch,value,MPEnote[ch],MPEold_note[ch],MPEscale[ch],MPEpitch[ch]);
			if(MPEold_note[ch] == note && MPEscale[ch] == i_scale && MPEpitch[ch] == pitch) {
				if(test) BPPrintMessage(1,odInfo,"• NoteOff %d pitch = %d -> ch = %d time = %ld\n",note,pitch,ch,(long)(time - MIDIsetUpTime));
				MPEnote[ch] = 0;
				MPEscale[ch] = -1;
				MPEpitch[ch] = -1;
				MPEreleased[ch] = ++MPEreleaseCount;
				return ch;
				}
			}
		for(ch = 1; ch < MAXCHAN; ch++) {
			if(test) BPPrintMessage(0,odInfo,"@@ NoteOff ch = %d  value = %d, MPEnote[ch] = %d, MPEold_note[ch] = %d, MPEscale[ch] = %d, MPEpitch[ch] == %d\n",ch,value,MPEnote[ch],MPEold_note[ch],MPEscale[ch],MPEpitch[ch]);
			if(MPEnote[ch] == note && MPEscale[ch] == i_scale && MPEpitch[ch] == pitch) {
				if(test) BPPrintMessage(1,odInfo,"•• NoteOff %d pitch = %d -> ch = %d time = %ld\n",note,pitch,ch,(long)(time - MIDIsetUpTime));
				MPEnote[ch] = 0;
				MPEscale[ch] = -1;
				MPEpitch[ch] = -1;
				MPEreleased[ch] = ++MPEreleaseCount;
				return ch;
				}
			if(status == NoteOn && value > 0 && MPEscale[ch] == i_scale && MPEpitch[ch] == pitch) return ch;
			}
		// Now we'll ignore 'pitch' (fixed 2026-10-13)
		for(ch = 1; ch < MAXCHAN; ch++) {
			if(test) BPPrintMessage(0,odInfo,"@@@ NoteOff ch = %d  value = %d, MPEnote[ch] = %d, MPEold_note[ch] = %d, MPEscale[ch] = %d, MPEpitch[ch] == %d\n",ch,value,MPEnote[ch],MPEold_note[ch],MPEscale[ch],MPEpitch[ch]);
			if(MPEnote[ch] == note && MPEscale[ch] == i_scale) {
				if(test) BPPrintMessage(1,odInfo,"••• NoteOff %d pitch = %d -> ch = %d time = %ld\n",note,pitch,ch,(long)(time - MIDIsetUpTime));
				MPEnote[ch] = 0;
				MPEscale[ch] = -1;
				MPEpitch[ch] = -1;
				MPEreleased[ch] = ++MPEreleaseCount;
				return ch;
				}
			if(status == NoteOn && value > 0 && MPEscale[ch] == i_scale && MPEpitch[ch] == pitch) return ch;
			}
		}
	if(status != NoteOn) return(0);
	// 2026-11-16: take the free channel released longest ago. A channel just released by a NoteOff still plays the
	// release of its note, which the pitchbend of the new note would shift, making a click on some synthesisers (Pianoteq).
	// note 7
	best = 0;
	for(ch = 1; ch < MAXCHAN; ch++) {
		if(test) BPPrintMessage(0,odInfo,"@ NoteOn ch = %d  value = %d, MPEnote[ch] = %d, MPEold_note[ch] = %d, MPEscale[ch] = %d, MPEpitch[ch] == %d\n",ch,value,MPEnote[ch],MPEold_note[ch],MPEscale[ch],MPEpitch[ch]);
		if(MPEnote[ch] == 0 && MPEscale[ch] == -1) {
			// Channel 10 (ch = 9) is for percussion in General MIDI: players of MIDI files turn its notes into drum sounds,
			// so it is only taken when no other channel is free
			if(best == 0 || (best == 9 && ch != 9) || (ch != 9 && MPEreleased[ch] < MPEreleased[best])) best = ch;
			}
		}
	if(best > 0) { // Record a new NoteOn
		ch = best;
		MPEnote[ch] = note;
		MPEscale[ch] = i_scale;
		MPEpitch[ch] = pitch;
		if(test) BPPrintMessage(1,odInfo,"• NoteOn %d pitch = %d -> ch = %d time = %ld\n",note,pitch,ch,(long)(time - MIDIsetUpTime));
		return ch;
		}
	return(0); // No space left, all 15 channels are busy
	}

int SendToDriver(int kcurrentinstance, int scale, int blockkey, Milliseconds time, int nseq, int *p_running_status, MIDI_Event *p_e) {
	// nseq is useless
	long count = 12L;
	int c1,c2,status,channel,result,type,i_scale,note,i_note,temp_note,this_note,keyclass,octave,temp_octave,value,sensitivity,correction,pitchbend_master;
	unsigned long done;
	byte midibyte;
	MIDI_Event pb_event;
	double frequency;
	int pitchBendValue;
	unsigned char pitchBendLSB, pitchBendMSB;
	char this_key[100];

	int check_corrections = FALSE;

	if(ChangedGrammar || ChangedSettings) return(FINISH);
	if(Panic || EmergencyExit) return(ABORT);
	if(!MIDIfileOn && !rtMIDI && !EventListOn) return(OK);
	// 2026-11-25 Ticks of the time base due before this event are sent first, in chronological order (see TimeBase.c)
	if((result = TimeBaseSendUntil(time,p_running_status)) != OK) return(result);
	LastTime = time;
	if(CsoundRT) { // 2026-12-30 Messages of scripts only: the notes are not sent to MIDI (note 21 of MakeSound())
		CsRTMidiMessage(p_e,((double) time) / 1000.);
		return(OK);
		}

	status = ByteToInt(p_e->status);
	channel = status % 16;
	note = ByteToInt(p_e->data1);
	type = status & 0xF0;

	value = ByteToInt(p_e->data2);
	if(p_e->type == TWO_BYTE_EVENT) p_e->data1 = 0;
	i_scale = -1;

//	BPPrintMessage(1,odInfo,"@@@ status %d, c1 = %d c2 = %d channel = %d, time = %ld ms\n",status,note,value,channel,(long)time);
	if(type != NoteOn && type != NoteOff) i_scale = blockkey = 0;
	// note 5
	if(MIDImicrotonality) {
		i_scale = FindScale(scale);
		if((type == NoteOn || type == NoteOff) && i_scale <= NumberScales && i_scale > 0) {
			// note 13
			if(EventListOn && !Exported_scale[i_scale]) {
				BPPrintMessage(0,odInfo,"👉 Exporting SCL and KBM of scale \"%s\"\n",*((*Scale)[i_scale].label));
				result = ExportScale(i_scale);
				Exported_scale[i_scale] = TRUE;
				}
			pitchbend_master = (int) PitchbendStart(kcurrentinstance);
			if(pitchbend_master > 0 && pitchbend_master < 16384) pitchbend_master -= DEFTPITCHBEND;
			else pitchbend_master = 0;
			channel = AssignUniqueChannel(type,note,value,i_scale,pitchbend_master,time);
		//	BPPrintMessage(0,odInfo,"@ key %d, value = %d scale = %d channel = %d\n",note,value,scale,channel);
			if(channel < 1) { // Added 2025-01-07
				if(SaidChannel < 5) {
					BPPrintMessage(1,odInfo,"=> No channel available for key #%d vel = %d pitch = %d time = %ld ms in SendToDriver()",note,value,pitchbend_master,(time - MIDIsetUpTime));
					if(SaidChannel == 4) BPPrintMessage(0,odInfo,"\n➡ Maybe more similar errors...\n");
					BPPrintMessage(1,odInfo,"\n");
					SaidChannel++;
					}
				channel = 0;
				}
			p_e->status = type + channel;
			// note 8
			if(type == NoteOff || (type == NoteOn && value == 0)) {
				if(MPEold_note[channel] == note) note = p_e->data1 = MPEnew_note[channel];
				MPEold_note[channel] = MPEnew_note[channel] = -1;
				}
			if(type == NoteOn && value > 0 && channel > 0) {
				if(blockkey < 0) blockkey = DefaultBlockKey;
				if(i_scale == 0) { // 12-grade equal tempered scale
					correction = 0;
					if(TraceMicrotonality) {
						keyclass = modulo(note - 60, 12);
						octave = 4 + floor((double) (note - 60)  / 12.);
						PrintThisNote(-1,note,0,-1,this_key);
						BPPrintMessage(0,odInfo,"§ key %d: \"%s\" channel %d\n",note,this_key,(channel+1));
						}
					}
				else {
					correction = (*(*Scale)[i_scale].deviation)[note] + (*(*Scale)[i_scale].blockkey_shift)[blockkey];
					if(ScaleKeyClass(i_scale,note,&octave) < 0) KeyNotInScale(i_scale,note); // 2026-12-28 - by Claude
					}
				// With a pitch bend sensitivity of 2 semitones, the entire pitch bend range (14-bit) will correspond to ± 2 semitones.
				// The 14-bit range is 16384 values (from 0 to 16383), with 8192 being the center (no pitch bend). Therefore, 2 semitones = 200 cents corresponds to 8192 units, and 1 cent is 8192 / 200 units
				sensitivity = 2; // semitones
				if(pitchbend_master != 0  && TraceMicrotonality) BPPrintMessage(0,odInfo,"--> with additional pitchbend value of %d\n",pitchbend_master);
				this_note = note;
				// note 8
				if(correction < -100 || correction >= 100) {
					int new_note = note + floor(correction / 100.);
					if(new_note >= 0 && new_note < MAXKEY) {
						correction -= 100. * (new_note - note);
						MPEold_note[channel] = note;
						note = p_e->data1 = new_note;
						MPEnote[channel] = MPEnew_note[channel] = note;
						}
					else {
						BPPrintMessage(0,odError,"=> Microtonality pitchbender out of range ± 200 cents: %d cents, key #%d, can't be processed\n",correction,note);
						correction = 0;
						}
					}
				if(TraceMicrotonality && i_scale > 0) {
					int basekey = (*Scale)[i_scale].basekey;
					int numnotes = (*Scale)[i_scale].numnotes;
					int baseoctave = (*Scale)[i_scale].baseoctave;
					double interval = (*Scale)[i_scale].interval;
					i_note = modulo(this_note - basekey, (*Scale)[i_scale].keyperiod);
					keyclass = ScaleKeyClass(i_scale,this_note,&octave); // 2026-12-28 - fixed by Claude
					double basekey_ratio = (*((*Scale)[i_scale].tuningratio))[0];
					temp_note = modulo(note - basekey, 12);
					temp_octave = baseoctave + floor((double) (note - basekey) / 12);
					frequency = (*Scale)[i_scale].basefreq * pow(2,((double)temp_note/12)) * pow(2,temp_octave - baseoctave);
					if(check_corrections) 
						BPPrintMessage(0,odInfo,"i_note = %d, keyclass = %d, numnotes = %d, basekey = %d, block key = %d, octave = %d\n",i_note,keyclass,numnotes,basekey,blockkey,octave);
					frequency = frequency * basekey_ratio;
					frequency = frequency * pow(2, ((double) correction / 1200.));
					frequency = frequency * A4freq / 440.;
					PrintThisNote(i_scale,this_note,0,-1,this_key);
					trim_digits_after_key_hash(this_key); // Remove the octave number after key#xx
					BPPrintMessage(0,odInfo,"§ key %d: \"%s\" channel %d, scale #%d (block key %d) ",this_note,this_key,(channel+1),i_scale,blockkey);
					if(note != this_note)
						BPPrintMessage(0,odInfo,"-> key %d ",note);
					BPPrintMessage(0,odInfo,"corr %d cents, freq %.3f Hz",correction,frequency);
					if(basekey != 60) BPPrintMessage(0,odInfo," — base key %d in scale",basekey);
					if(basekey_ratio < 0.9 || basekey_ratio > 1.1) BPPrintMessage(0,odInfo,", ratio %;3f",basekey_ratio);
					BPPrintMessage(0,odInfo,"\n");
					}
				// note 9
				pitchBendValue = pitchbend_master + DEFTPITCHBEND + (int)(correction * (0.01 * DEFTPITCHBEND / sensitivity));
				if(pitchBendValue < 0) {
					if(ToldPitchbend++ < 4) BPPrintMessage(0,odError,"=> Pitchbender out of range has been set to 0\n");
					pitchBendValue = 0;
					}
				if(pitchBendValue > 16383) {
					if(ToldPitchbend++ < 4) BPPrintMessage(0,odError,"=> Pitchbender out of range has been set to 16383\n");
					pitchBendValue = 16383;
					}
				pitchBendLSB = pitchBendValue & 0x7F; // Lower 7 bits
				pitchBendMSB = (pitchBendValue >> 7) & 0x7F; // Upper 7 bits
				pb_event.type = NORMAL_EVENT; // 2024-10-03
				pb_event.status = PitchBend + channel;
				pb_event.data1 = pitchBendLSB;  // Pitch Bend LSB
				pb_event.data2 = pitchBendMSB;  // Pitch Bend MSB
			//  BPPrintMessage(0,odInfo,"• pitchBendValue channel %d: %d = %d %d %d\n",(channel + 1),pitchBendValue,(int)pb_event.status,(int)pb_event.data1,(int)pb_event.data2);
				if(rtMIDI) eventCount = SendToStack(pb_event,time,kcurrentinstance,i_scale,eventCount);
				else if(MIDIfileOn && MIDIfileOpened) {  // Send pitchbend to MIDI file
					midibyte = pb_event.status;
					if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
					midibyte = pb_event.data1;
					if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
					midibyte = pb_event.data2;
					if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
					if(TraceMIDIinteraction) 
						BPPrintMessage(0,odInfo,"Sending pitchbend to MIDI file: %d %d %d\n",pb_event.status,pb_event.data1,pb_event.data2);
					if(TabfilePtr != NULL) WriteToTab(time,&pb_event);
					}
				}
			}
		}
	if(rtMIDI) {
  		if(trace_driver)
			BPPrintMessage(0,odInfo,"Sending MIDI event to stack, date = %ld ms,\tstatus = %ld,\tdata1 = %ld,\tdata2 = %ld\n",(long)time,(long)p_e->status,(long)p_e->data1,(long)p_e->data2);
		if((result = MIDIflush(FALSE,FALSE)) != OK) return result;
		if(ChangedGrammar || ChangedSettings) {
	//	if(ChangedGrammar) {
			eventCount = 0L;
	/*		LastTime = MIDIsetUpTime + (TimeStopped / 1000L);
			Tcurr = LastTime / Time_res;
			BPPrintMessage(1,odInfo,"return FINISH\n"); */
			return FINISH;
			}
		eventCount = SendToStack(*p_e,time,kcurrentinstance,i_scale,eventCount);
		if((result = CleanUpBuffer()) != OK) return result;
		if((type == NoteOn) && FirstNoteOn) {
			FirstNoteOn = FALSE;
			initTime = (UInt64) getClockTime(); // Microseconds
			if(check_corrections) {
				BPPrintMessage(1,odInfo,"First NoteOn at %ld ms\n",(long)(initTime / 1000L));
				}
			} 
		return(OK);
		}

	// The following is for MIDI files
	if(!MIDIfileOn || !MIDIfileOpened) return OK;
	status = type + channel;
	if(TabfilePtr != NULL) WriteToTab(time,p_e);
	// if(type == ChannelPressure) BPPrintMessage(1,odInfo,"+ SendToDriver() time = %ld channel = %d p_e->type = %d type = %d\tc1 = %d\tc2 = %d\n",(long)time,channel,ByteToInt(p_e->type),type,ByteToInt(p_e->data1),ByteToInt(p_e->data2));
	if(p_e->type == RAW_EVENT || p_e->type == TWO_BYTE_EVENT) {
		// BPPrintMessage(1,odInfo,"++ SendToDriver() time = %ld channel = %d p_e->type = %d type = %d\tc1 = %d\tc2 = %d\n",(long)time,channel,ByteToInt(p_e->type),type,ByteToInt(p_e->data1),ByteToInt(p_e->data2));
		if(p_e->type == TWO_BYTE_EVENT) {
			// 2026-12-13 A data byte above 127 was read as a status byte, and the following bytes as a delta time: a pressure of 254 shifted
			// every following event of ShapesInRhythm.mid by 2048 s - fixed by Claude
			if(p_e->data2 > 127) {
				BPPrintMessage(0,odError,"=> Err. SendToDriver(). Value %d of status %d set to 127\n",(int)p_e->data2,(int)p_e->status);
				p_e->data2 = 127;
				}
			midibyte = p_e->status;
			if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
			}
		midibyte = p_e->data2;
		if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
		*p_running_status = 0;
		return(OK);
		}
	if(ItemCapture) *p_running_status = 0;
	if(trace_driver) 
		BPPrintMessage(1,odInfo,"++ SendToDriver() time = %ld channel = %d type = %d\tc1 = %d\tc2 = %d\n",(long)time,channel,type,ByteToInt(p_e->data1),ByteToInt(p_e->data2));
	// Store if volume
	if(type == NoteOn && CurrentVolume[channel+1] == -1)
		CurrentVolume[channel+1] = DeftVolume;
	if(type == ControlChange) {
		c1 = ByteToInt(p_e->data1);
		if(c1 == VolumeControl[channel+1]) {
			CurrentVolume[channel+1] = ByteToInt(p_e->data2);
			}
		}
	if(status != *p_running_status || type == ChannelMode /* || type == ProgramChange */) {
		// Send the full Midi event
		*p_running_status = status;
		if(p_e->data1 > 255) {
			BPPrintMessage(0,odError,"=> Err. SendToDriver(). p_e->data1 = %d\n",p_e->data1);
			p_e->data1 = 127;
			}
		if(p_e->data2 > 255) {
			BPPrintMessage(0,odError,"=> Err. SendToDriver(). p_e->data2 = %d\n",p_e->data2);
			p_e->data2 = 127;
			}
		midibyte = status;
		if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
		midibyte = p_e->data1;
		if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
		midibyte = p_e->data2;
		if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
		if(trace_driver) 
			BPPrintMessage(1,odInfo,"Full event status = %d c1 = %d c2= %d time = %ld\n",status,ByteToInt(p_e->data1),ByteToInt(p_e->data2),(long)time);
		}
	else {
		// Skip the status byte, send only data ("running status")
		if(p_e->data1 > 255) {
			BPPrintMessage(0,odError,"=> Err. SendToDriver(). p_e->data1 = %d\n",p_e->data1);
			p_e->data1 = 127;
			}
		if(p_e->data2 > 255) {
			BPPrintMessage(0,odError,"=> Err. SendToDriver(). p_e->data2 = %d\n",p_e->data2);
			p_e->data2 = 127;
			}
		c1 = ByteToInt(p_e->data1);
		c2 = ByteToInt(p_e->data2);
		p_e->type = RAW_EVENT;
		p_e->data2 = c1;
		midibyte = status;
		if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
		// Normally, MIDI files accept running status, but our procedure doesn't allow the accumulation of large streams.
		midibyte = c1;
		if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
		if(type != ChannelPressure && type != ProgramChange) {
			p_e->time = time;
			p_e->type = RAW_EVENT;
			p_e->data2 = c2;
			midibyte = c2;
			if(WriteMIDIbyte(time,midibyte) != OK) return(ABORT);
			}
		else BPPrintMessage(0,odError,"=> Err. SendToDriver(). type == ChannelPressure\n");
		}
//	BPPrintMessage(1,odInfo,"@@@@ test\n");
	return(OK);
	}

long SendToStack(MIDI_Event event,Milliseconds time,int kcurrentinstance,int i_scale,long count) {
	long time_now; // 2026-11-21: signed, otherwise (time - time_now) wrapped to a huge value when an event was late, and the loop never ended
	int result;
	if(!ComputeWhilePlay) {
		if(FirstEventTime == 0L) FirstEventTime = getClockTime() / 1000;
		check_stop_instructions(time);
		while(TRUE) {
			time_now = (long)((getClockTime() - TimeStopped) / 1000 - FirstEventTime); // Milliseconds
			if((result=stop(1,"SendToStack")) != OK) return(count);
			if((time - time_now) <= AdvanceTime) break;
			if(eventCount > 0L) { // 2026-11-16: send the stacked events whose date has come while waiting
				if(MIDIflush(TRUE,FALSE) != OK) return(eventCount);
				count = eventCount;
				}
			WaitABit(5); // milliseconds
			}
		}
	eventStack[count] = event;
	eventStack[count].time = 1000 * time;
	eventStack[count].instance = kcurrentinstance;
	eventStack[count].scale = i_scale;
	eventStack[count].order = EventOrder++;
	count++;
	return count;
	}

int AllNotesOffAllChannels(int verbose) {
	int rs,key,channel;
	unsigned char midiData[4];
	int dataSize = 3;
	if(!rtMIDI) {
		BPPrintMessage(0,odError,"=> All Notes Off won't work since MIDI output is not active");	
		return(OK);
		}
	if(verbose) 
		BPPrintMessage(1,odInfo,"Sending AllNotesOff on all channels\n");
	for(channel=0; channel < MAXCHAN; channel++) {
		WaitABit(10); // Wait for 10 ms
		midiData[0] = ControlChange + channel;
		midiData[1] = 123; // All Notes Off
		midiData[2] = 0;
		sendMIDIEvent(-1,0,OUTmidi,0,midiData,dataSize,0); // Sending immediately
		}
	WaitABit(10);
	return(OK);
	}

int AllControlsOffAllChannels(int verbose) {
	int rs,key,channel,ii;
	unsigned char midiData[4];
	int dataSize = 3;
	if(!rtMIDI) {
		BPPrintMessage(0,odError,"=> Resetting controls won't work since MIDI output is not active");	
		return(OK);
		}
	if(verbose) 
		BPPrintMessage(1,odInfo,"Resetting controls on all channels\n");
	for(channel=0; channel < MAXCHAN; channel++) {
		for(ii= 0; ii < 32; ii++) {
			midiData[0] = ControlChange + channel;
			midiData[1] = 64 + ii;
			midiData[2] = 0;
			sendMIDIEvent(-1,0,OUTmidi,0,midiData,dataSize,0);
			}
		midiData[0] = PitchBend + channel;
		midiData[1] = 0x00;
		midiData[2] = 0x40;
		sendMIDIEvent(-1,0,OUTmidi,0,midiData,dataSize,0);

		midiData[0] = ControlChange + channel;
		midiData[1] = VolumeControl[channel+1];
		midiData[2] = DEFTVOLUME;
		sendMIDIEvent(-1,0,OUTmidi,0,midiData,dataSize,0);

		midiData[0] = ControlChange + channel;
		midiData[1] = PanoramicControl[channel+1];
		midiData[2] = DEFTPANORAMIC;
		sendMIDIEvent(-1,0,OUTmidi,0,midiData,dataSize,0);

		midiData[0] = ControlChange + channel;
		midiData[1] = 1; // Modulation MSB
		midiData[2] = 0;
		sendMIDIEvent(-1,0,OUTmidi,0,midiData,dataSize,0);

		midiData[0] = ControlChange + channel;
		midiData[1] = 33; // Modulation LSB
		midiData[2] = 0;
		sendMIDIEvent(-1,0,OUTmidi,0,midiData,dataSize,0);

		midiData[0] = ChannelPressure + channel;
		midiData[1] = 0;
		midiData[2] = 0;
		sendMIDIEvent(-1,0,OUTmidi,0,midiData,2,0);
		}
	WaitABit(10);
	return(OK);
	}

int CaptureMidiEvent(Milliseconds time,int nseq,MIDI_Event *p_e) {
	MIDIcode **ptr;
	Milliseconds currenttime;
	long size;

	size = (long) MyGetHandleSize((Handle)Stream.code);
	size = (size / sizeof(MIDIcode)) - 5L;
	if(Stream.i >= size) {
		ptr = Stream.code;
		if((ptr = (MIDIcode**)IncreaseSpace((Handle)ptr)) == NULL) return MISSED;
		Stream.code = ptr;
		}
	if(Stream.i == ZERO) {
		currenttime = ZERO;
		DataOrigin = time;
		}
	else currenttime = time - DataOrigin;
	switch(p_e->type) {
		case RAW_EVENT:
			(*Stream.code)[Stream.i].time = currenttime;
			(*Stream.code)[Stream.i].byte = ByteToInt(p_e->data2);
			(*Stream.code)[Stream.i].sequence = nseq;
			Stream.i++;
			break;
		case TWO_BYTE_EVENT:
			(*Stream.code)[Stream.i].time = currenttime;
			(*Stream.code)[Stream.i].byte = ByteToInt(p_e->status);
			(*Stream.code)[Stream.i].sequence = nseq;
			Stream.i++;
			(*Stream.code)[Stream.i].time = currenttime;
			(*Stream.code)[Stream.i].byte = ByteToInt(p_e->data2);
			(*Stream.code)[Stream.i].sequence = nseq;
			Stream.i++;
			break;
		case NORMAL_EVENT:
			(*Stream.code)[Stream.i].time = currenttime;
			(*Stream.code)[Stream.i].byte = ByteToInt(p_e->status);
			(*Stream.code)[Stream.i].sequence = nseq;
			Stream.i++;
			(*Stream.code)[Stream.i].time = currenttime;
			(*Stream.code)[Stream.i].byte = ByteToInt(p_e->data1);
			(*Stream.code)[Stream.i].sequence = nseq;
			Stream.i++;
			(*Stream.code)[Stream.i].time = currenttime;
			(*Stream.code)[Stream.i].byte = ByteToInt(p_e->data2);
			(*Stream.code)[Stream.i].sequence = nseq;
			Stream.i++;
		}
return OK;
	}

int CleanUpBuffer(void) {
	UInt64 time_now;
	int r = OK;
	static long half;
	half = eventCountMax / 2L;
	time_now = getClockTime(); // microseconds
	if(eventCount > eventCountMax) {
	//	BPPrintMessage(1,odInfo,"%.3f s, time_now = %ld\n",(time_now - initTime)/1000000.,(long)time_now);
		while(eventCount > half) { 
		// Reaching half the limit of the buffer
			WaitNextMIDIevent(10L); // Sleep until the next event, at most 10 milliseconds
			if((r = MIDIflush(TRUE,FALSE)) != OK) break;
			if(ChangedGrammar || ChangedSettings) break;
			}
		}
	return r;
	}

#define PITCH_BEND_CENTER 8192   // Center value of pitch bend (no bend)
#define PITCH_BEND_RANGE  200    // ±200 cents

double calculate_pitchbend_cents(unsigned char lsb, unsigned char msb) {
	// Combine the 7-bit LSB and MSB into a 14-bit value
	int pitch_bend_value = (msb << 7) | lsb;

	// Calculate the deviation from the center position
	int deviation_from_center = pitch_bend_value - PITCH_BEND_CENTER;

	// Calculate the range in cents (±200 cents)
	double correction_in_cents = (double)deviation_from_center * PITCH_BEND_RANGE / PITCH_BEND_CENTER;
	return correction_in_cents;
	}

int GetThisNote(char* line,int* p_thekey,int* p_channel,int ignorechannel) {
	char *p,*q,line2[MAXLIN];
	int i,j,pitchclass,octave,l;

	i = j = 0; while(MySpace(line[i])) i++;
	strcpy(line2,line);
	if(NoteConvention == KEYS) {
		while(line[i] != '\0' && line[i] == KeyString[j]) {
			i++; j++;
			}
		if(KeyString[j] != '\0') return(MISSED);
		*p_thekey = GetInteger(YES,line2,&i);
		if(*p_thekey == INT_MAX) return(MISSED);
		}
	else {
		for(pitchclass=0; pitchclass < 12; pitchclass++) {
			p = &line2[i];
			switch(NoteConvention) {
				case FRENCH: {
					q = &Frenchnote[pitchclass][0]; l = strlen(Frenchnote[pitchclass]);
					if(l > 0 && Match(TRUE,&p,&q,l) && isdigit(p[l])) goto CONT;
					p = &line2[i];
					q = &AltFrenchnote[pitchclass][0]; l = strlen(AltFrenchnote[pitchclass]);
					if(l > 0 && Match(TRUE,&p,&q,l) && isdigit(p[l])) goto CONT;
					break;
					}
				case ENGLISH: {
					q = &Englishnote[pitchclass][0]; l = strlen(Englishnote[pitchclass]);
					if(l > 0 && Match(TRUE,&p,&q,l) && isdigit(p[l])) goto CONT;
					p = &line2[i];
					q = &AltEnglishnote[pitchclass][0]; l = strlen(AltEnglishnote[pitchclass]);
					if(l > 0 && Match(TRUE,&p,&q,l) && isdigit(p[l])) goto CONT;
					break;
					}
				case INDIAN:
					q = &Indiannote[pitchclass][0]; l = strlen(Indiannote[pitchclass]);
					if(l > 0 && Match(TRUE,&p,&q,l) && isdigit(p[l])) goto CONT;
					p = &line2[i];
					q = &AltIndiannote[pitchclass][0]; l = strlen(AltIndiannote[pitchclass]);
					if(l > 0 && Match(TRUE,&p,&q,l) && isdigit(p[l])) goto CONT;
					break;
				}
			}
		return(MISSED);
	CONT:
		while(!isdigit(line[i]) && line[i] != '\0') i++;
		if(NoteConvention == FRENCH) {
			if(line[i] == '0' && line[i+1] == '0' && line[i+2] == '0') {
				octave = 0; i += 3;
				goto CONT2;
				}
			if(line[i] == '0' && line[i+1] == '0') {
				octave = 1; i += 2;
				goto CONT2;
				}
			}
		if(NoteConvention == ENGLISH || NoteConvention == INDIAN) {
			if(line[i] == '0' && line[i+1] == '0') {
				octave = 0; i += 2;
				goto CONT2;
				}
			}
		if((octave=GetInteger(YES,line2,&i)) == INT_MAX) return(MISSED);
		if(NoteConvention == FRENCH) octave += 2;
		if(NoteConvention == ENGLISH || NoteConvention == INDIAN) octave++;
		
	CONT2:
		*p_thekey = 12 * octave + pitchclass;
		*p_thekey += (C4key - 60);
	//	BPPrintMessage(0,odInfo,"\nkey = %d Englishnote[pitchclass] = %s AltEnglishnote[pitchclass] = %s pitchclass = %d octave = %d NameChoice[pitchclass] = %d\n",*p_thekey,Englishnote[pitchclass],pitchclass,octave,NameChoice[pitchclass]);
		}
	if(ignorechannel) return(OK);
	while(MySpace(line[i])) i++;
	strcpy(Message,"channel");
	p = &line2[i]; q = &(Message[0]);
	if(!Match(FALSE,&p,&q,strlen(Message))) return(MISSED);
	while(!isdigit(line[i]) && line[i] != '\0') i++;
	if((*p_channel=GetInteger(YES,line2,&i)) == INT_MAX) return(MISSED);
	return(OK);
	}


int PrintThisNote(int i_scale,int key,int channel,int wind,char* line) {
	// wind is not used
	int pitchclass, octave;
	char channelstring[20];
	if(key < 0) {
		strcpy(line,"<void>");
		return(OK);
		}
	channelstring[0] = '\0';
	if(channel > 0) my_sprintf(channelstring," channel %ld",(long)channel);
	// BPPrintMessage(0,odInfo,"i_scale = %d key =  %d NumberScales = %d NoteConvention = %d\n",i_scale,key,NumberScales,NoteConvention);

	if(i_scale > NumberScales) {
		BPPrintMessage(0,odError,"=> Error: i_scale (%ld) > NumberScales (%d)\n",(long)i_scale,NumberScales);
		return(OK);
		}

	// 2026-12-28 A key not used by the scale is named in the note convention (see ScaleKeyClass()) - fixed by Claude
	int keyclass = (i_scale > 0) ? ScaleKeyClass(i_scale,key,&octave) : -1;
	if(keyclass >= 0) {
		my_sprintf(line,"%s%d%s",*((*(*Scale)[i_scale].notenames)[keyclass]),octave,channelstring);
		}	
	else {	
	/*	key -= (C4key - 60);
		pitchclass = modulo(key,12); */
		pitchclass = modulo((key - C4key),12);
		octave = (key - pitchclass) / 12;
		if(NameChoice[pitchclass] == 1 && pitchclass == 0) octave--;
		if(NameChoice[pitchclass] == 1 && pitchclass == 11) octave++;
		switch(NoteConvention) {
			case FRENCH:
				octave -= 2;
				switch(octave) {
					case -2:
						if(NameChoice[pitchclass] == 0)
							my_sprintf(line,"%s000%s",Frenchnote[pitchclass],channelstring);
						else
							my_sprintf(line,"%s000%s",AltFrenchnote[pitchclass],channelstring);
						break;
					case -1:
						if(NameChoice[pitchclass] == 0)
							my_sprintf(line,"%s00%s",Frenchnote[pitchclass],channelstring);
						else
							my_sprintf(line,"%s00%s",AltFrenchnote[pitchclass],channelstring);
						break;
					default:
						if(NameChoice[pitchclass] == 0)
							my_sprintf(line,"%s%ld%s",Frenchnote[pitchclass],(long)octave,channelstring);
						else
							my_sprintf(line,"%s%ld%s",AltFrenchnote[pitchclass],(long)octave,channelstring);
						break;
					}
				break;
			case ENGLISH:
				octave--;
				switch(octave) {
					case -1:
						if(NameChoice[pitchclass] == 0)
							my_sprintf(line,"%s00%s",Englishnote[pitchclass],channelstring);
						else
							my_sprintf(line,"%s00%s",AltEnglishnote[pitchclass],channelstring);
						break;
					default:
						if(NameChoice[pitchclass] == 0)
							my_sprintf(line,"%s%ld%s",Englishnote[pitchclass],(long)octave,channelstring);
						else
							my_sprintf(line,"%s%ld%s",AltEnglishnote[pitchclass],(long)octave,channelstring);
						break;
					}
				break;
			case INDIAN:
				octave--;
				switch(octave) {
					case -1:
						if(NameChoice[pitchclass] == 0)
							my_sprintf(line,"%s00%s",Indiannote[pitchclass],channelstring);
						else
							my_sprintf(line,"%s00%s",AltIndiannote[pitchclass],channelstring);
						break;
					default:
						if(NameChoice[pitchclass] == 0)
							my_sprintf(line,"%s%ld%s",Indiannote[pitchclass],(long)octave,channelstring);
						else
							my_sprintf(line,"%s%ld%s",AltIndiannote[pitchclass],(long)octave,channelstring);
						break;
					}
				break;
			default: // This includes 'KEYS'
				my_sprintf(line,"%s%ld%s",KeyString,(long)key,channelstring);
				break;
			}
		}
	trim_digits_after_key_hash(line); // Remove the octave number after key#xx
	return(OK);
	}

int WriteToTab(Milliseconds clocktime,MIDI_Event *p_e) {
	int status_with_channel = p_e->status;
	int data1 = p_e->data1;
	int data2 = p_e->data2;
	int part = 0;
	int dataSize = 3;
	int channel = status_with_channel & 0x0F;
	int status = status_with_channel - channel;
	char this_key[100];
	strcpy(this_key,"");
	if(TabfileStart == -1L) {
		TabfileStart = clocktime;
		}
	clocktime -= TabfileStart;

	int key = data1;
	NoteConvention = ENGLISH;
	PrintThisNote(0,key,0,-1,this_key);

	// Write to the simple tab file
	fprintf(TabfilePtr,"%ld\t%d\t%d\t%d\n",(long)clocktime,status,data1,data2);

	// Write to the detailed tsv file
	if(status == PitchBend) {
		fprintf(TsvFilePtr, "%ld\t\tpitchbend\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
	//	pb2_done = TRUE;
		}
	else {
		if(status == ChannelPressure) {
			dataSize = 2;
			fprintf(TsvFilePtr, "%ld\t\tpressure\t%d\t%d\t%d\t%d\t\t%d\n",clocktime,dataSize,part,status,data2,(channel + 1));
		//	press2_done = TRUE;
			}
		else if(status == NoteOff || (status == NoteOn && data2 == 0)) {
			fprintf(TsvFilePtr, "%ld\t%s\tNoteOff\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,this_key,dataSize,part,status,data1,data2,(channel + 1));
		//	note2_done = TRUE;
			}
		else if(status == NoteOn) {
			fprintf(TsvFilePtr, "%ld\t%s\tNoteOn\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,this_key,dataSize,part,status,data1,data2,(channel + 1));
		//	note2_done = TRUE;
			}
		else if(status == ControlChange) {
			if(data1 == 64) 
				fprintf(TsvFilePtr, "%ld\t\tpedal\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 65) 
				fprintf(TsvFilePtr, "%ld\t\tportamento\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 66) 
				fprintf(TsvFilePtr, "%ld\t\tsostenuto\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 67) 
				fprintf(TsvFilePtr, "%ld\t\tsoft\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 7) 
				fprintf(TsvFilePtr, "%ld\t\tvolume MSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 39) 
				fprintf(TsvFilePtr, "%ld\t\tvolume LSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 11) 
				fprintf(TsvFilePtr, "%ld\t\texpression MSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 43) 
				fprintf(TsvFilePtr, "%ld\t\texpression LSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 10) 
				fprintf(TsvFilePtr, "%ld\t\tpanoramic MSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 42) 
				fprintf(TsvFilePtr, "%ld\t\tpanoramic LSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 1) 
				fprintf(TsvFilePtr, "%ld\t\tmodulation MSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 33) 
				fprintf(TsvFilePtr, "%ld\t\tmodulation LSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 8) 
				fprintf(TsvFilePtr, "%ld\t\tbalance MSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else if(data1 == 40) 
				fprintf(TsvFilePtr, "%ld\t\tbalance LSB\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
			else
				fprintf(TsvFilePtr, "%ld\t\tcontrol\t%d\t%d\t%d\t%d\t%d\t%d\n",clocktime,dataSize,part,status,data1,data2,(channel + 1));
		//	ctrl2_done = TRUE;
			}
		}
	return OK;
	}

void send_note(char* note) {
	CURL *curl = curl_easy_init();
	if(!curl) return;
	char *esc_note = curl_easy_escape(curl, note, 0);
	if(!esc_note) {
		curl_easy_cleanup(curl);
		return;
		}
	char url[2048];
	snprintf(url, sizeof(url),
		"%s?note=%s",
		UrlToPush,
		esc_note);
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS,2000L);
	CURLcode res = curl_easy_perform(curl);
	if(res != CURLE_OK) {
		BPPrintMessage(0, odError,
			"send_note() GET failed: %s\n",
			curl_easy_strerror(res));
		}
	curl_free(esc_note);
	curl_easy_cleanup(curl);
	}