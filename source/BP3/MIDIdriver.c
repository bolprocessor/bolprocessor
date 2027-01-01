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

// Comments "// note N (microtonality)" in this file refer to the numbered notes of the technical description of this algorithm: https://bolprocessor.org/tech-analysis-of-microtonality/

#include "-BP3.h"
#include "-BP3decl.h"

int test_first_events = 0;
int trace_all_interactions = 0;
int trace_messages = 0;

// DECLARATIONS

#if defined(_WIN64)
	void CALLBACK MyMIDIInProc(HMIDIIN, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR);
    // Global variables for MIDI device handle
	static HMIDIOUT hMIDIout[MAXPORTS];
	static HMIDIIN hMIDIin[MAXPORTS];
	// 2026-12-17 One buffer per input for SysEx messages (MIM_LONGDATA), e.g. the positions of the faders of the controller
	static MIDIHDR SysExInHdr[MAXPORTS];
	static char SysExInBuffer[MAXPORTS][256];
	static int SysExInPrepared[MAXPORTS];
	static void WinSysExBuffer(int device,int on) {
		if(device < 0 || device >= MAXPORTS || hMIDIin[device] == NULL) return;
		if(on) {
			if(SysExInPrepared[device]) return;
			memset(&SysExInHdr[device],0,sizeof(MIDIHDR));
			SysExInHdr[device].lpData = SysExInBuffer[device];
			SysExInHdr[device].dwBufferLength = sizeof(SysExInBuffer[device]);
			if(midiInPrepareHeader(hMIDIin[device],&SysExInHdr[device],sizeof(MIDIHDR)) != MMSYSERR_NOERROR) return;
			SysExInPrepared[device] = TRUE;
			midiInAddBuffer(hMIDIin[device],&SysExInHdr[device],sizeof(MIDIHDR));
			}
		else {
			if(!SysExInPrepared[device]) return;
			midiInUnprepareHeader(hMIDIin[device],&SysExInHdr[device],sizeof(MIDIHDR));
			SysExInPrepared[device] = FALSE;
			}
		return;
		}
	DWORD WINAPI MidiMessageThread(LPVOID);
#endif

#if defined(__APPLE__)
	MIDIClientRef MIDIoutputClient, MIDIinputClient;
	MIDIPortRef MIDIoutPort, MIDIinPort[MAXPORTS];
	MIDIEndpointRef MIDIoutputdestination[MAXPORTS],MIDIinputdestination[MAXPORTS];
	static int *sourceIndices[MAXPORTS];
	static void MyMIDIReadProc(const MIDIPacketList*,void*,void*);
	int IsMIDIDestinationActive(MIDIEndpointRef endpoint) {
		int32_t offline;
		OSStatus result;
		// Check if the endpoint is offline
		result = MIDIObjectGetIntegerProperty(endpoint, kMIDIPropertyOffline, &offline);
		// 2026-12-07: virtual endpoints created by programs (e.g. "FluidSynth virtual port") have no "offline" property,
		// so they were refused with an error. They exist only while their program runs, hence are online.
		if(result == kMIDIUnknownProperty) return(true);
		if(result != noErr) {
			BPPrintMessage(0,odError,"=> Error getting MIDIObjectGetIntegerProperty\n");
			return(false);
			}
		// Return true if the device is online (offline == 0)
		return(offline == 0);
		}
	#include <pthread.h>
	#include <mach/mach.h>
	#include <mach/thread_policy.h>
#endif

int SetRealTimeThread(int on) {
	// 2026-11-16: started by the web server, the console runs with a low priority, and the system groups its wake-ups:
	// WaitABit(10) lasted 40 to 60 ms in real-time MIDI, so events came late. During its sleeps, mysleep() gives the thread
	// the time-constraint policy of audio and MIDI applications, which makes wake-ups punctual (10 ms ± 1), then restores
	// the standard policy, so that computations never run with a real-time priority that could disturb a synthesiser.
	#if defined(__APPLE__)
	static uint32_t period = 0, computation, constraint;
	static int failed = FALSE;
	kern_return_t result;
	if(failed) return(MISSED);
	if(on) {
		thread_time_constraint_policy_data_t policy;
		if(period == 0) {
			mach_timebase_info_data_t timebase;
			double ticks_per_ms;
			mach_timebase_info(&timebase);
			ticks_per_ms = 1000000. * (double) timebase.denom / (double) timebase.numer;
			period = (uint32_t) (10. * ticks_per_ms);
			computation = (uint32_t) (2. * ticks_per_ms);
			constraint = (uint32_t) (5. * ticks_per_ms);
			}
		policy.period = period;
		policy.computation = computation;
		policy.constraint = constraint;
		policy.preemptible = TRUE;
		result = thread_policy_set(pthread_mach_thread_np(pthread_self()),THREAD_TIME_CONSTRAINT_POLICY,
			(thread_policy_t) &policy,THREAD_TIME_CONSTRAINT_POLICY_COUNT);
		}
	else {
		thread_standard_policy_data_t standard;
		standard.no_data = 0;
		result = thread_policy_set(pthread_mach_thread_np(pthread_self()),THREAD_STANDARD_POLICY,
			(thread_policy_t) &standard,THREAD_STANDARD_POLICY_COUNT);
		}
	if(result != KERN_SUCCESS) {
		failed = TRUE;
		BPPrintMessage(0,odWarning,"=> Could not set the priority of real-time MIDI (error %d): timing may be less accurate\n",(int) result);
		return(MISSED);
		}
	#endif
	return(OK);
	}

#if defined(__linux__)
// 2026-12-03: an ALSA input or output is a port of a client ("client:port" in the MIDI settings, MIDIinputport[] and MIDIoutputport[]),
// since a device may have several ports on the same client. A setting without a port (older files) takes the first suitable port of its client.

static int AlsaPortTaken(int input, int index, int client, int port, int busy[]) {
	// TRUE if this client:port is already assigned to another input (or output)
	int j, max;
	max = input ? MaxInputPorts : MaxOutputPorts;
	for(j = 0; j < max; j++) {
		if(j == index || !busy[j]) continue;
		if(input && MIDIinput[j] == client && MIDIinputport[j] == port) return TRUE;
		if(!input && MIDIoutput[j] == client && MIDIoutputport[j] == port) return TRUE;
		}
	return FALSE;
	}

static int AlsaPortUsable(int input, snd_seq_port_info_t *pinfo) {
	int cap, need;
	cap = snd_seq_port_info_get_capability(pinfo);
	if(input) need = SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ;
	else need = SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE;
	if((cap & need) != need || (cap & SND_SEQ_PORT_CAP_NO_EXPORT)) return FALSE;
	return TRUE;
	}

static int AlsaFindPort(int input, int index, int mode, int busy[], int *p_client, int *p_port, char *name) {
	// mode 0: by name and client:port (or client if the settings give no port)
	// mode 1: by name, preferring the client:port of the settings among ports with the same name
	// mode 2: by client:port, or the first suitable port of the client if the settings give no port
	// mode 3: first port available (an input whose name is that of an output is skipped)
	snd_seq_client_info_t *cinfo;
	snd_seq_port_info_t *pinfo;
	int client, port, j, score, best, my_client, wantedclient, wantedport, isoutput;
	const char *port_name, *wantedname;
	if(input) {
		wantedclient = MIDIinput[index]; wantedport = MIDIinputport[index]; wantedname = MIDIinputname[index];
		}
	else {
		wantedclient = MIDIoutput[index]; wantedport = MIDIoutputport[index]; wantedname = MIDIoutputname[index];
		}
	my_client = snd_seq_client_id(Seq_handle);
	snd_seq_client_info_alloca(&cinfo);
	snd_seq_port_info_alloca(&pinfo);
	best = 0;
	snd_seq_client_info_set_client(cinfo,-1);
	while(snd_seq_query_next_client(Seq_handle,cinfo) == 0) {
		client = snd_seq_client_info_get_client(cinfo);
		if(client == 0 || client == my_client) continue; // System client and BP3's own ports
		snd_seq_port_info_set_client(pinfo,client);
		snd_seq_port_info_set_port(pinfo,-1);
		while(snd_seq_query_next_port(Seq_handle,pinfo) == 0) {
			if(!AlsaPortUsable(input,pinfo)) continue;
			port = snd_seq_port_info_get_port(pinfo);
			port_name = snd_seq_port_info_get_name(pinfo);
			if(AlsaPortTaken(input,index,client,port,busy)) continue;
			score = 0;
			switch(mode) {
				case 0:
				case 1:
					if(strcmp(port_name,wantedname) == 0) {
						if(client == wantedclient && (wantedport < 0 || port == wantedport)) score = 2;
						else if(mode == 1) score = 1;
						}
					break;
				case 2:
					if(client == wantedclient && (wantedport < 0 || port == wantedport)) score = 2;
					break;
				default:
					score = 1;
					if(input) { // 2024-10-06
						isoutput = FALSE;
						for(j = 0; j < MaxOutputPorts; j++)
							if(strcmp(port_name,MIDIoutputname[j]) == 0) isoutput = TRUE;
						if(isoutput) score = 0;
						}
					break;
				}
			if(score > best) {
				best = score;
				*p_client = client; *p_port = port;
				strncpy(name,port_name,MAXNAME - 1);
				name[MAXNAME - 1] = '\0';
				if(best == 2) return OK;
				}
			}
		}
	if(best > 0) return OK;
	return MISSED;
	}

static void AlsaListMorePorts(int input, int busy[]) {
	// List the ports not assigned to an input (or output)
	snd_seq_client_info_t *cinfo;
	snd_seq_port_info_t *pinfo;
	int client, port, my_client, found = FALSE;
	my_client = snd_seq_client_id(Seq_handle);
	snd_seq_client_info_alloca(&cinfo);
	snd_seq_port_info_alloca(&pinfo);
	snd_seq_client_info_set_client(cinfo,-1);
	while(snd_seq_query_next_client(Seq_handle,cinfo) == 0) {
		client = snd_seq_client_info_get_client(cinfo);
		if(client == 0 || client == my_client) continue;
		snd_seq_port_info_set_client(pinfo,client);
		snd_seq_port_info_set_port(pinfo,-1);
		while(snd_seq_query_next_port(Seq_handle,pinfo) == 0) {
			if(!AlsaPortUsable(input,pinfo)) continue;
			port = snd_seq_port_info_get_port(pinfo);
			if(AlsaPortTaken(input,-1,client,port,busy)) continue;
			if(!found) {
				if(input) BPPrintMessage(0,odInfo,"\n🎶 More MIDI input options are available:\n");
				else BPPrintMessage(0,odInfo,"\n🎶 More MIDI output options are available:\n");
				found = TRUE;
				}
			BPPrintMessage(0,odInfo,"MIDI %s = %d:%d « %s »\n",input ? "input" : "output",client,port,snd_seq_port_info_get_name(pinfo));
			}
		}
	}
#endif

// LIST MIDI PORTS

int ListMIDIPorts(void) {
	// 2026-12-19 Option --list-midi: lists the MIDI outputs and inputs of the system, opening none, so that the interface can show them before a performance
	// One line per port: "MIDI output = NUMBER: « NAME »" or "MIDI input = NUMBER: « NAME »", NUMBER being client:port on Linux
	int nout = 0, nin = 0;
	#if defined(_WIN64)
		MIDIOUTCAPS moc;
		MIDIINCAPS mic;
		UINT i, numout, numin;
		numout = midiOutGetNumDevs();
		numin = midiInGetNumDevs();
		for(i = 0; i < numout; i++) {
			if(midiOutGetDevCaps(i,&moc,sizeof(MIDIOUTCAPS)) != MMSYSERR_NOERROR) continue;
			BPPrintMessage(0,odInfo,"MIDI output = %d: « %s »\n",(int)i,moc.szPname);
			nout++;
			}
		for(i = 0; i < numin; i++) {
			if(midiInGetDevCaps(i,&mic,sizeof(mic)) != MMSYSERR_NOERROR) continue;
			BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »\n",(int)i,mic.szPname);
			nin++;
			}
	#endif
	#if defined(__APPLE__)
		OSStatus status;
		MIDIClientRef client;
		MIDIEndpointRef endpoint;
		CFStringRef endpointName;
		ItemCount i, count;
		char name[MAXNAME];
		status = MIDIClientCreate(CFSTR("BP3 list"),NULL,NULL,&client); // Starts the MIDI server if needed, so that devices are counted
		if(status != noErr) {
			if(status == kMIDINoConnection) BPPrintMessage(0,odError,"=> No connection to the CoreMIDI server\n");
			else BPPrintMessage(0,odError,"=> MIDIClientCreate failed: OSStatus = %d\n",(int)status);
			return ABORT;
			}
		count = MIDIGetNumberOfDestinations();
		for(i = 0; i < count; i++) {
			endpoint = MIDIGetDestination(i);
			if(!IsMIDIDestinationActive(endpoint)) continue;
			endpointName = NULL;
			if(MIDIObjectGetStringProperty(endpoint,kMIDIPropertyName,&endpointName) != noErr) continue;
			CFStringGetCString(endpointName,name,sizeof(name),kCFStringEncodingUTF8);
			CFRelease(endpointName);
			BPPrintMessage(0,odInfo,"MIDI output = %d: « %s »\n",(int)i,name);
			nout++;
			}
		count = MIDIGetNumberOfSources();
		for(i = 0; i < count; i++) {
			endpoint = MIDIGetSource(i);
			if(!IsMIDIDestinationActive(endpoint)) continue;
			endpointName = NULL;
			if(MIDIObjectGetStringProperty(endpoint,kMIDIPropertyName,&endpointName) != noErr) continue;
			CFStringGetCString(endpointName,name,sizeof(name),kCFStringEncodingUTF8);
			CFRelease(endpointName);
			BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »\n",(int)i,name);
			// 2027-01-01 Name of this input in programs made with JUCE, such as Dexed: that of its device comes first (_synthub.php starts copies of Dexed with their own input)
			{
			MIDIEntityRef entity = 0;
			MIDIDeviceRef device = 0;
			char devicename[MAXNAME];
			if(MIDIEndpointGetEntity(endpoint,&entity) == noErr && entity != 0 && MIDIEntityGetDevice(entity,&device) == noErr && device != 0
				&& MIDIObjectGetStringProperty(device,kMIDIPropertyName,&endpointName) == noErr) {
				CFStringGetCString(endpointName,devicename,sizeof(devicename),kCFStringEncodingUTF8);
				CFRelease(endpointName);
				if(strncasecmp(name,devicename,strlen(devicename)) != 0) BPPrintMessage(0,odInfo,"Full name of MIDI input %d: « %s %s »\n",(int)i,devicename,name);
				}
			}
			nin++;
			}
		MIDIClientDispose(client);
	#endif
	#if defined(__linux__)
		snd_seq_t *handle;
		snd_seq_client_info_t *cinfo;
		snd_seq_port_info_t *pinfo;
		int error, input, client, port, my_client;
		if((error = snd_seq_open(&handle,"default",SND_SEQ_OPEN_DUPLEX,0)) < 0) {
			BPPrintMessage(0,odError,"=> Error opening ALSA sequencer « %s »\n",snd_strerror(error));
			return ABORT;
			}
		my_client = snd_seq_client_id(handle);
		snd_seq_client_info_alloca(&cinfo);
		snd_seq_port_info_alloca(&pinfo);
		for(input = 0; input < 2; input++) {
			snd_seq_client_info_set_client(cinfo,-1);
			while(snd_seq_query_next_client(handle,cinfo) == 0) {
				client = snd_seq_client_info_get_client(cinfo);
				if(client == 0 || client == my_client) continue;
				snd_seq_port_info_set_client(pinfo,client);
				snd_seq_port_info_set_port(pinfo,-1);
				while(snd_seq_query_next_port(handle,pinfo) == 0) {
					if(!AlsaPortUsable(input,pinfo)) continue;
					port = snd_seq_port_info_get_port(pinfo);
					BPPrintMessage(0,odInfo,"MIDI %s = %d:%d « %s »\n",input ? "input" : "output",client,port,snd_seq_port_info_get_name(pinfo));
					if(input) nin++; else nout++;
					}
				}
			}
		snd_seq_close(handle);
	#endif
	if(nout == 0) BPPrintMessage(0,odInfo,"No MIDI output available\n");
	if(nin == 0) BPPrintMessage(0,odInfo,"No MIDI input available\n");
	return OK;
	}

// OPEN MIDI SYSTEM

// 2026-12-20 In real-time Csound, SuperCollider and OSC, MIDI ports are only used for interaction (input, silent notes, ticks, lights).
// A port named in the MIDI settings of the project which is not connected (e.g. a controller replaced by TouchOSC) is then not
// replaced by another one: the device found by its number or by default had nothing to do with it, and its name replaced the
// one of the project ("Name(s) of MIDI input or/and output changed..."), so that saving the page lost the settings.
// It is marked in MIDIinputMissing[] or MIDIoutputMissing[], and nothing is sent to it or read from it.
char MIDIinputMissing[MAXPORTS], MIDIoutputMissing[MAXPORTS];

static int WillKeepUnconnected(int input,int index) {
	// 2026-12-20 TRUE if a port not found by its name will be kept unconnected (see KeepUnconnected()); nothing is changed
	char *name;
	if(index < 0 || index >= MAXPORTS) return FALSE;
	name = input ? MIDIinputname[index] : MIDIoutputname[index];
	return (CsoundRT && name[0] != '\0');
	}

static int PortsToAssign(int input,int max,int *done_port) {
	// 2026-12-20 Number of ports not found by their names that will be assigned by number or by default.
	// Those kept unconnected are not counted, so that no message announces them and no error is given for them.
	int index,n = 0;
	for(index = 0; index < max; index++) {
		if(done_port[index]) continue;
		if(WillKeepUnconnected(input,index)) continue;
		n++;
		}
	return n;
	}

static int KeepUnconnected(int input,int index) {
	if(!WillKeepUnconnected(input,index)) return FALSE;
	if(input) MIDIinputMissing[index] = TRUE;
	else MIDIoutputMissing[index] = TRUE;
	return TRUE;
	}

int initializeMIDISystem(void) {
	int found,changed,fixed,index;
	char filename[MAXNAME];
	int i, j, firstchoice, result, error, done_input, busyforoutput, done_inputport[MAXPORTS], done_output, done_outputport[MAXPORTS], busyinput[MAXPORTS], busyoutput[MAXPORTS];
	char more_outputs, more_inputs;
	char name[MAXNAME],firstname[MAXNAME];
	FILE * ptr;

	read_midisetup(); // This will modify MIDIinput[], MIDIoutput[], MIDIoutputname[] and MIDIinputname
	changed = fixed = 0;
	done_input = done_output = 0;
	for(i = 0; i < MAXPORTS; i++) MIDIinputMissing[i] = MIDIoutputMissing[i] = FALSE;
	for(i = 0; i < MAXPORTS; i++) {
		busyoutput[i] = done_outputport[i] = 0;
		busyinput[i] = done_inputport[i] = 0;
		}
    #if defined(_WIN64)
		MIDIOUTCAPS moc;
		MIDIINCAPS mic;
		int theport, ok;
		MMRESULT resultopen;
		for (theport = 0; theport < MAXPORTS; theport++) {
			hMIDIout[theport] = NULL;
			hMIDIin[theport] = NULL;
			}
		BPPrintMessage(0,odInfo, "🎹 Setting up MIDI\n");
		// Get the number of MIDI out devices in the system
		UINT numMidiOutDevs = midiOutGetNumDevs();
		if(numMidiOutDevs == 0) {
			BPPrintMessage(0,odInfo,"No MIDI output device available\n");
			}
		else BPPrintMessage(0,odInfo,"%d MIDI output devices available, we need %d\n",numMidiOutDevs,MaxOutputPorts);
		UINT numMidiInDevs = midiInGetNumDevs();
		if(numMidiInDevs == 0) {
			BPPrintMessage(0,odInfo,"No MIDI input device available\n");
			}
		else BPPrintMessage(0,odInfo,"%d MIDI input devices available, we need %d\n",numMidiInDevs,MaxInputPorts);

		// Assign output ports to those with names
		for(index = 0; index < MaxOutputPorts; index++) {
			if(strlen(MIDIoutputname[index]) == 0) continue;
			for(i = 0; i < numMidiOutDevs; i++) {
				if(midiOutGetDevCaps(i, &moc, sizeof(MIDIOUTCAPS)) != MMSYSERR_NOERROR) {
					BPPrintMessage(0,odError,"Error retrieving MIDI device capabilities #%d\n",i);
					busyoutput[i] = 1;
					continue; // Skip to next device
					}
				if(strcmp(moc.szPname,MIDIoutputname[index]) == 0) {
					busyoutput[i] = 1;
					resultopen = midiOutOpen(&hMIDIout[i], i, 0,0,CALLBACK_NULL);
					if(resultopen != MMSYSERR_NOERROR) {
						char errorText[256]; // Buffer to hold the error description
						midiInGetErrorText(resultopen, errorText, sizeof(errorText)); // Get the error text
						BPPrintMessage(0,odError, "=> Error opening MIDI output on %s\n%s\n", MIDIoutputname[index], errorText);
						continue;
						}
					if(trace_all_interactions) BPPrintMessage(0,odInfo, "MIDI output = %d: « %s » (handle: %p)", i, moc.szPname, (void*)hMIDIout[i]);
					else BPPrintMessage(0,odInfo, "MIDI output = %d: « %s »", i, moc.szPname);
					BPPrintMessage(0,odInfo," 👉 the name of your choice\n");
					done_output++; done_outputport[index] = 1;
					if(MIDIoutput[index] != i) fixed = 1;
					MIDIoutput[index] = (int) i;
					break;
					}
				}
			if(!done_outputport[index] && !WillKeepUnconnected(FALSE,index)) BPPrintMessage(0,odError,"=> No valid output for « %s »\n",MIDIoutputname[index]);
			}

		// Assign input ports to those with names
		for(index = 0; index < MaxInputPorts; index++) {
			if(strlen(MIDIinputname[index]) == 0) continue;
			for(i = 0; i < numMidiInDevs; i++) {
				if(busyinput[i]) continue;
				if(midiInGetDevCaps(i, &mic, sizeof(mic)) != MMSYSERR_NOERROR) {
					BPPrintMessage(0,odError,"Error retrieving MIDI input device capabilities #%d\n",i);
					busyinput[i] = 1;
					continue; // Skip to next device
					}
	 /*         busyforoutput = FALSE; // 2026-05-24
				for(j = 0; j < MaxOutputPorts; j++) {
					if(MIDIoutput[j] == i) busyforoutput = TRUE;
					}
				if(busyforoutput) continue; */
				if(strcmp(mic.szPname,MIDIinputname[index]) == 0) {
					busyinput[i] = 1;
					resultopen = midiInOpen(&hMIDIin[i], i, (DWORD_PTR)MyMIDIInProc, (DWORD_PTR)i, CALLBACK_FUNCTION);
					if(resultopen != MMSYSERR_NOERROR) {
						char errorText[256]; // Buffer to hold the error description
						midiInGetErrorText(resultopen, errorText, sizeof(errorText)); // Get the error text
						BPPrintMessage(0,odError, "=> Error opening MIDI input on « %s »\n%s\n", MIDIinputname[index], errorText);
						continue; // Skip to the next device
						}
					WinSysExBuffer(i,TRUE); // 2026-12-17 SysEx input
					if(midiInStart(hMIDIin[i]) != MMSYSERR_NOERROR) {
						BPPrintMessage(0,odError,"=> Error starting MIDI input on « %s »\n",MIDIinputname[index]);
						continue; // Skip to next device
						}
					if(trace_all_interactions) BPPrintMessage(0,odInfo,"MIDI input = %d: « %s » (handle: %p)",i,mic.szPname,(void*)hMIDIin[i]);
					else BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »",i,mic.szPname);
					BPPrintMessage(0,odInfo," 👉 the name of your choice\n");
					done_input++; done_inputport[index] = 1;
					if(MIDIinput[index] != i) fixed = 1;
					MIDIinput[index] = (int)i;
					/*  sourceIndices[index] = (int*)malloc(sizeof(int));
					 *sourceIndices[index] = index; */
					if(!Interactive)
						BPPrintMessage(0,odInfo, "MIDI input %d makes BP3 interactive\n", MIDIinput[index]);
					Interactive = TRUE;
					break;
					}
				}
			if(!done_inputport[index] && !WillKeepUnconnected(TRUE,index)) BPPrintMessage(0,odError,"=> No valid input for « %s »\n",MIDIinputname[index]);
			}

		// Assign output ports to those without names but possibly with numbers
		if(done_output <  MaxOutputPorts) {
			if(PortsToAssign(FALSE,MaxOutputPorts,done_outputport) > 0)
				BPPrintMessage(0,odInfo,"Trying to assign ports to %d output(s) without names but possibly with numbers\n",PortsToAssign(FALSE,MaxOutputPorts,done_outputport));
			for(index = 0; index < MaxOutputPorts; index++) {
				if(done_outputport[index]) continue;
				if(KeepUnconnected(FALSE,index)) continue; // 2026-12-20
				found = 0; firstchoice = -1;
				for(i = 0; i < numMidiOutDevs; i++) {
					if(busyoutput[i]) continue;
					if(midiOutGetDevCaps(i, &moc, sizeof(MIDIOUTCAPS)) != MMSYSERR_NOERROR) {
						BPPrintMessage(0,odError,"Error retrieving MIDI device capabilities #%d\n",i);
						busyoutput[i] = 1;
						continue; // Skip to next device
						}
					resultopen = midiOutOpen(&hMIDIout[i], i, 0,0,CALLBACK_NULL);
					if(resultopen != MMSYSERR_NOERROR) {
						char errorText[256]; // Buffer to hold the error description
						midiInGetErrorText(resultopen, errorText, sizeof(errorText)); // Get the error text
						BPPrintMessage(0,odError, "=> Error opening MIDI output device #%d\n%s\n", i, errorText);
						busyoutput[i] = 1;
						continue;
						}
					if(firstchoice < 0) firstchoice = i;
					if(!found && MIDIoutput[index] == i) {
						strcpy(MIDIoutputname[index], moc.szPname);
						BPPrintMessage(0,odInfo, "MIDI output = %d: « %s »", i, MIDIoutputname[index]);
						BPPrintMessage(0,odInfo," 👉 the number of your choice\n");
						done_output++;
						busyoutput[i] = 1;
						found = 1;
						changed = 1;
						break;
						}
					}
				if(!found) {
					if(firstchoice >= 0) {
						midiOutGetDevCaps(firstchoice, &moc, sizeof(MIDIOUTCAPS));
						BPPrintMessage(0,odInfo,"MIDI output = %d: « %s »",firstchoice,moc.szPname);
						BPPrintMessage(0,odInfo," 👉 choice by default\n");
						strcpy(MIDIoutputname[index],moc.szPname); // 2026-12-20 was 'name', never set on Windows: the name saved was garbage
						done_output++;
						busyoutput[firstchoice] = 1;
						MIDIoutput[index] = firstchoice;
						changed = 1;
						}
					}
				}
			}
		if(!done_output && PortsToAssign(FALSE,MaxOutputPorts,done_outputport) > 0) BPPrintMessage(0,odError,"=> No port is available for a MIDI output\n");

		// Assign input ports to those without names but possibly with numbers
		if(done_input <  MaxInputPorts) {
			if(PortsToAssign(TRUE,MaxInputPorts,done_inputport) > 0)
				BPPrintMessage(0,odInfo,"Trying to assign ports to %d input(s) without names but possibly with numbers\n",PortsToAssign(TRUE,MaxInputPorts,done_inputport));
			for(index = 0; index < MaxInputPorts; index++) {
				if(done_inputport[index]) continue;
				if(KeepUnconnected(TRUE,index)) continue; // 2026-12-20
				found = 0; firstchoice = -1;
				for(i = 0; i < numMidiInDevs; i++) {
					if(busyinput[i]) continue;
					busyforoutput = FALSE; // 2024-10-06
					for(j = 0; j < MaxOutputPorts; j++) {
						if(MIDIoutput[j] == i) busyforoutput =TRUE;
						}
					if(busyforoutput) continue;
					if(midiInGetDevCaps(i, &mic, sizeof(mic)) != MMSYSERR_NOERROR) {
						BPPrintMessage(0,odError,"=> Error retrieving MIDI input device capabilities #%d\n",i);
						busyinput[i] = 1;
						continue; // Skip to next device
						}
					resultopen = midiInOpen(&hMIDIin[i], i, (DWORD_PTR)MyMIDIInProc, (DWORD_PTR)i, CALLBACK_FUNCTION);
					if(resultopen != MMSYSERR_NOERROR) {
						char errorText[256]; // Buffer to hold the error description
						midiInGetErrorText(resultopen, errorText, sizeof(errorText)); // Get the error text
						BPPrintMessage(0,odError, "=> Error opening MIDI input device #%d.\n%s\n", i, errorText);
						busyinput[i] = 1;
						continue; // Skip to the next device
						}
					WinSysExBuffer(i,TRUE); // 2026-12-17 SysEx input
					if(midiInStart(hMIDIin[i]) != MMSYSERR_NOERROR) {
						BPPrintMessage(0,odError,"=> Error starting MIDI input #%d\n",i);
						busyinput[i] = 1;
						continue; // Skip to next device
						}
					if(firstchoice < 0) firstchoice = i;
					if(!found && MIDIinput[index] == i) {
						BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »",i,mic.szPname);
						BPPrintMessage(0,odInfo," 👉 the number of your choice\n");
						strcpy(MIDIinputname[index],mic.szPname);
						busyinput[i] = 1;
						done_input++;
						if(!Interactive)
							BPPrintMessage(0,odInfo, "MIDI input %d makes BP3 interactive\n", MIDIinput[index]);
						Interactive = TRUE;
						found = 1;
						changed = 1;
						break;
						}
					}
				if(!found) {
					if(firstchoice >= 0) {
						midiInGetDevCaps(firstchoice, &mic, sizeof(mic));
						BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »",firstchoice,mic.szPname);
						BPPrintMessage(0,odInfo," 👉 choice by default\n");
						strcpy(MIDIinputname[index],mic.szPname);
						done_input++;
						busyinput[firstchoice] = 1;
						MIDIinput[index] = firstchoice;
						changed = 1;
						if(!Interactive)
							BPPrintMessage(0,odInfo, "MIDI input %d makes BP3 interactive\n", MIDIinput[index]);
						Interactive = TRUE;
						continue;
						}
					}
				}
			}
		if(!done_input && PortsToAssign(TRUE,MaxInputPorts,done_inputport) > 0) BPPrintMessage(0,odError,"=> No port is available for a MIDI input\n");

		// Suggest more options
		more_outputs = more_inputs = 0;
		for(i = 0; i < numMidiOutDevs; i++) if(!busyoutput[i]) more_outputs = 1;
		for(i = 0; i < numMidiInDevs; i++) if(!busyinput[i]) more_inputs = 1;
		if(more_outputs) {
			BPPrintMessage(0,odInfo,"\n🎶 More MIDI output options are available:\n");
			for(i = 0; i < numMidiOutDevs; i++) {
				if(busyoutput[i]) continue;
				midiOutGetDevCaps(i, &moc, sizeof(MIDIOUTCAPS));
				if(0 && midiOutOpen(&hMIDIout[i], i, 0,0,CALLBACK_NULL) != MMSYSERR_NOERROR) {
					continue; // Skip to next device
					}
				BPPrintMessage(0,odInfo,"MIDI output = %d: « %s »\n",i,moc.szPname); 
			//  BPPrintMessage(0,odInfo,"MIDI output = %d: « %s » (handle %p)\n",i,moc.szPname,(void*)hMIDIout[i]);
			//  midiOutClose(hMIDIout[i]);
				hMIDIout[i] = NULL;
				}
			}
		if(more_inputs) {
			BPPrintMessage(0,odInfo,"\n🎶 More MIDI input options are available:\n");
			for(i = 0; i < numMidiInDevs; i++) {
				if(busyinput[i]) continue;
				midiInGetDevCaps(i, &mic, sizeof(mic));
				if(0 && midiInOpen(&hMIDIin[i], i, (DWORD_PTR)MyMIDIInProc, (DWORD_PTR) i, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
					continue; // Skip to next device
					}
				BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »\n",i,mic.szPname);
				// BPPrintMessage(0,odInfo,"MIDI intput = %d: « %s » (handle %p)\n",i,mic.szPname,(void*)hMIDIin[i]);
				// midiInClose(hMIDIin[i]);
				hMIDIin[i] = NULL;
				}
			}
    #endif
    #if defined(__APPLE__)
		OSStatus status;
		MIDIEndpointRef src, outputdestination, inputdestination;
		CFStringRef endpointName;
		MIDIoutPort = -1;
		for(index = 0; index < MAXPORTS; index++) {
			sourceIndices[index] = NULL;
			}
		BPPrintMessage(0,odInfo,"\n🎹 Setting up MacOS MIDI system\n");
		status = MIDIClientCreate(CFSTR("MIDIcheck Client"),NULL,NULL,&MIDIoutputClient);
		if(status != noErr) {
			if(status == kMIDINoConnection) {
				BPPrintMessage(0, odError,"=> No connection to the CoreMIDI server\n");
				// 2026-11-29 Seen when MAMP.app started Apache with its privileged helper, outside the user's session
				BPPrintMessage(0, odError,"=> If this console was started by the web server, the server is probably running outside your session (e.g. Apache started by MAMP's helper). Stop Apache, then start it again from your session, for instance in a Terminal: /Applications/MAMP/Library/bin/apachectl start\n");
				}
			else
				BPPrintMessage(0, odError,
						"MIDIClientCreate failed: OSStatus = %d (0x%08X)\n",
						(int)status, (unsigned int)status);
			BPPrintMessage(0, odError,
				"=> Could not create MIDI client\n");
			return(FALSE);
			}
		status = MIDIOutputPortCreate(MIDIoutputClient,CFSTR("Output Port"),&MIDIoutPort);
		if(status != noErr) {
			BPPrintMessage(0,odError,"=> Error: Could not create output port\n");
			return(FALSE);
			}
		ItemCount outputCount = MIDIGetNumberOfDestinations();
		if(outputCount == 0) {
			BPPrintMessage(0,odError,"=> Warning: No MIDI output available\n");
			return(FALSE);
			}
		status = MIDIClientCreate(CFSTR("MIDI Client"),NULL,NULL,&MIDIinputClient);
		if(status != noErr) {
			BPPrintMessage(0,odError,"=> Error: Could not create MIDI input client\n");
			return(FALSE);
			}
		ItemCount inputCount = MIDIGetNumberOfSources();
		if(inputCount == 0) {
			BPPrintMessage(0,odError,"=> Warning: No MIDI input available\n");
			return(FALSE);
			}
		// Assign output ports to those with names
		for(index = 0; index < MaxOutputPorts; index++) {
			for(i = 0; i < outputCount; i++) {
				outputdestination = MIDIGetDestination(i);
				if(!IsMIDIDestinationActive(outputdestination)) {
					BPPrintMessage(0,odError,"This MIDI (output) %d is inactive\n",i);
					continue;
					}
				endpointName = NULL;
				if(MIDIObjectGetStringProperty(outputdestination, kMIDIPropertyName, &endpointName) == noErr) {
					CFStringGetCString(endpointName, name, sizeof(name), kCFStringEncodingUTF8);
					if(strcmp(name,MIDIoutputname[index]) == 0) {
						BPPrintMessage(0,odInfo,"MIDI output = %d: « %s »",i,name);
						BPPrintMessage(0,odInfo," 👉 the name of your choice\n");
						done_output++; done_outputport[index] = 1;
						if(MIDIoutput[index] != i) fixed = 1;
						MIDIoutput[index] = (int) i;
						busyoutput[i] = 1;
						MIDIoutputdestination[index] = MIDIGetDestination(MIDIoutput[index]);
						break;
						}
					}
				}
			}
		// Assign input ports to those with names
		for(index = 0; index < MaxInputPorts; index++) {
			for(i = 0; i < inputCount; i++) {
				status = MIDIInputPortCreate(MIDIinputClient, CFSTR("Input Port"),MyMIDIReadProc,NULL,&MIDIinPort[index]);
				if(status != noErr) {
					BPPrintMessage(0,odError,"=> Error: Could not create input port with MIDI Protocol 1.0\n");
					return(FALSE);
					}
				inputdestination = MIDIGetSource(i);
				endpointName = NULL;
				if(MIDIObjectGetStringProperty(inputdestination, kMIDIPropertyName, &endpointName) == noErr) {
					CFStringGetCString(endpointName, name, sizeof(name), kCFStringEncodingUTF8);
					if(!IsMIDIDestinationActive(inputdestination)) {
						BPPrintMessage(0,odError,"This MIDI input %d is inactive\n",i);
						continue;
						}
					// 2026-12-17 An input chosen by its name is no longer refused when an output has the same index, as on Windows (2026-05-24):
					// sources and destinations are numbered separately, so a controller used as input and output (e.g. "Control" of the
					// APC mini mk2, whose pads are lit by the output, see PadGroups.c) lost its input whenever both had the same index - fixed by Claude
					if(strcmp(name,MIDIinputname[index]) == 0) {
						BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »",i,name);
						BPPrintMessage(0,odInfo," 👉 the name of your choice\n");
						done_input++; done_inputport[index] = 1;
						if(MIDIinput[index] != i) fixed = 1;
						MIDIinput[index] = (int) i;
						busyinput[i] = 1;
						MIDIinputdestination[index] = MIDIGetDestination(MIDIinput[index]);
						src = MIDIGetSource(MIDIinput[index]);
						sourceIndices[index] = (int*)malloc(sizeof(int)); 
						*sourceIndices[index] = index;
						MIDIPortConnectSource(MIDIinPort[index],src,sourceIndices[index]);
						if(!Interactive)
							BPPrintMessage(0,odInfo, "MIDI input %d makes BP3 interactive\n", MIDIinput[index]);
						Interactive = TRUE;
						break;
						}
					}
				}
			}
		// Assign output ports to those without names but possibly with numbers
		if(done_output <  MaxOutputPorts) {
			if(PortsToAssign(FALSE,MaxOutputPorts,done_outputport) > 0)
				BPPrintMessage(0,odInfo,"Trying to assign ports to %d output(s) without names but possibly with numbers\n",PortsToAssign(FALSE,MaxOutputPorts,done_outputport));
			for(index = 0; index < MaxOutputPorts; index++) {
				if(done_outputport[index]) continue;
				if(KeepUnconnected(FALSE,index)) continue; // 2026-12-20
				found = 0; firstchoice = -1;
				for(i = 0; i < outputCount; i++) {
					if(busyoutput[i]) continue;
					outputdestination = MIDIGetDestination(i);
					if(!IsMIDIDestinationActive(outputdestination)) {
						BPPrintMessage(0,odError,"This MIDI (output) %d is inactive\n",i);
						continue;
						}
					endpointName = NULL;
					if(MIDIObjectGetStringProperty(outputdestination, kMIDIPropertyName, &endpointName) == noErr) {
						CFStringGetCString(endpointName, name, sizeof(name), kCFStringEncodingUTF8);
						if(firstchoice < 0) firstchoice = i;
						if(!found && MIDIoutput[index] == i) {
							BPPrintMessage(0,odInfo,"MIDI output = %d: « %s »",i,name);
							BPPrintMessage(0,odInfo," 👉 the number of your choice\n");
							strcpy(MIDIoutputname[index],name);
							done_output++;
							busyoutput[i] = 1;
							MIDIoutputdestination[index] = MIDIGetDestination(MIDIoutput[index]);
							found = 1;
							changed = 1;
							break;
							}
						}
					}
				if(!found) {
					if(firstchoice >= 0) {
						outputdestination = MIDIGetDestination(firstchoice);
						endpointName = NULL;
						if(MIDIObjectGetStringProperty(outputdestination, kMIDIPropertyName, &endpointName) == noErr) {
							CFStringGetCString(endpointName, name, sizeof(name), kCFStringEncodingUTF8);
							BPPrintMessage(0,odInfo,"MIDI output = %d: « %s »",firstchoice,name);
							BPPrintMessage(0,odInfo," 👉 choice by default\n");
							strcpy(MIDIoutputname[index],name);
							done_output++;
							busyoutput[firstchoice] = 1;
							MIDIoutput[index] = firstchoice;
							changed = 1;
							MIDIoutputdestination[index] = MIDIGetDestination(MIDIoutput[index]);
							}
						}
					else BPPrintMessage(0,odInfo,"No port is available for a new output\n");
					}
				}
			}
		// Assign input ports to those without names but possibly with numbers
		if(done_input <  MaxInputPorts) {
			if(PortsToAssign(TRUE,MaxInputPorts,done_inputport) > 0)
				BPPrintMessage(0,odInfo,"Trying to assign ports to %d input(s) without names but possibly with numbers\n",PortsToAssign(TRUE,MaxInputPorts,done_inputport));
			for(index = 0; index < MaxInputPorts; index++) {
				if(done_inputport[index]) continue;
				if(KeepUnconnected(TRUE,index)) continue; // 2026-12-20
				found = 0; firstchoice = -1;
				for(i = 0; i < inputCount; i++) {
					if(busyinput[i]) continue;
					status = MIDIInputPortCreate(MIDIinputClient, CFSTR("Input Port"),MyMIDIReadProc,NULL,&MIDIinPort[index]);
					if(status != noErr) {
						BPPrintMessage(0,odError,"=> Error: Could not create input port with MIDI Protocol 1.0\n");
						return(FALSE);
						}
					inputdestination = MIDIGetSource(i);
					endpointName = NULL;
					if(MIDIObjectGetStringProperty(inputdestination, kMIDIPropertyName, &endpointName) == noErr) {
						CFStringGetCString(endpointName, name, sizeof(name), kCFStringEncodingUTF8);
						busyforoutput = FALSE; // 2024-10-06
						for(j = 0; j < MaxOutputPorts; j++) {
							if(MIDIoutput[j] == i) busyforoutput =TRUE;
							}
						if(busyforoutput) continue;
						if(firstchoice < 0) firstchoice = i;
						if(!found && MIDIinput[index] == i) {
							BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »",i,name);
							BPPrintMessage(0,odInfo," 👉 the number of your choice\n");
							strcpy(MIDIinputname[index],name);
							done_input++;
							busyinput[i] = 1;
							MIDIinputdestination[index] = MIDIGetDestination(MIDIinput[index]);
							src = MIDIGetSource(MIDIinput[index]);
							sourceIndices[index] = (int*)malloc(sizeof(int)); 
							*sourceIndices[index] = index;
							MIDIPortConnectSource(MIDIinPort[index],src,sourceIndices[index]);
							if(!Interactive)
								BPPrintMessage(0,odInfo, "MIDI input %d makes BP3 interactive\n", MIDIinput[index]);
							Interactive = TRUE;
							found = 1;
							changed = 1;
							break;
							}
						}
					}
				if(!found) {
					if(firstchoice >= 0) {
						inputdestination = MIDIGetSource(firstchoice);
						endpointName = NULL;
						if(MIDIObjectGetStringProperty(inputdestination, kMIDIPropertyName, &endpointName) == noErr) {
							CFStringGetCString(endpointName, name, sizeof(name), kCFStringEncodingUTF8);
							BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »",firstchoice,name);
							BPPrintMessage(0,odInfo," 👉 choice by default\n");
							strcpy(MIDIinputname[index],name);
							done_input++;
							busyinput[firstchoice] = 1;
							MIDIinput[index] = firstchoice;
							changed = 1;
							MIDIinputdestination[index] = MIDIGetDestination(MIDIinput[index]);
							src = MIDIGetSource(MIDIinput[index]);
							sourceIndices[index] = (int*)malloc(sizeof(int)); 
							*sourceIndices[index] = index;
							MIDIPortConnectSource(MIDIinPort[index],src,sourceIndices[index]);
							if(!Interactive)
								BPPrintMessage(0,odInfo, "MIDI input %d makes BP3 interactive\n", MIDIinput[index]);
							Interactive = TRUE;
							}
						}
					else BPPrintMessage(0,odInfo,"No port is available for the new input\n");
					}
				}
			}
		// Suggest more options
		more_outputs = more_inputs = 0;
		for(i = 0; i < outputCount; i++) if(!busyoutput[i]) more_outputs = 1;
		for(i = 0; i < inputCount; i++) if(!busyinput[i]) more_inputs = 1;
		if(more_outputs) {
			BPPrintMessage(0,odInfo,"\n🎶 More MIDI output options are available:\n");
			for(i = 0; i < outputCount; i++) {
				if(busyoutput[i]) continue;
				outputdestination = MIDIGetDestination(i);
				endpointName = NULL;
				if(MIDIObjectGetStringProperty(outputdestination, kMIDIPropertyName, &endpointName) == noErr) {
					CFStringGetCString(endpointName, name, sizeof(name), kCFStringEncodingUTF8);
					BPPrintMessage(0,odInfo,"MIDI output = %d: « %s »\n",i,name);
					}
				}
			}
		if(more_inputs) {
			BPPrintMessage(0,odInfo,"\n🎶 More MIDI input options are available:\n");
			for(i = 0; i < inputCount; i++) {
				if(busyinput[i]) continue;
				inputdestination = MIDIGetSource(i);
				endpointName = NULL;
				if(MIDIObjectGetStringProperty(inputdestination, kMIDIPropertyName, &endpointName) == noErr) {
					CFStringGetCString(endpointName, name, sizeof(name), kCFStringEncodingUTF8);
					BPPrintMessage(0,odInfo,"MIDI input = %d: « %s »\n",i,name);
					}
				}
			}
    #endif
    #if defined(__linux__)
		const char *how[4] = {"the name and number of your choice","the name of your choice","the number of your choice","choice by default"};
		int client, port_id, pass;
		char somename[64];
		BPPrintMessage(0,odInfo,"\n🎹 Setting up Linux MIDI system\n");
		if((error = snd_seq_open(&Seq_handle, "default", SND_SEQ_OPEN_DUPLEX, 0)) < 0) {
			BPPrintMessage(0,odError, "=> Error opening ALSA sequencer « %s »\n", snd_strerror(error));
			return ABORT;
			}
		snd_seq_set_client_name(Seq_handle, "BP3 client");

		// Create the ports of BP3, one for each output and input, so that each is connected to its own client:port
		// 2026-12-03: an output port of BP3 is read by the device (CAP_READ), an input port written by it (CAP_WRITE)
		for(i = 0; i < MaxOutputPorts; i++) {
			my_sprintf(somename, "Output Port %d", i);
			Out_port[i] = snd_seq_create_simple_port(Seq_handle, somename,SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ,SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
			if(Out_port[i] < 0)
				BPPrintMessage(0,odError,"=> Failed to create output port %d. %s\n", i,snd_strerror(Out_port[i]));
			}
		for(i = 0; i < MaxInputPorts; i++) {
			my_sprintf(somename, "Input Port %d", i);
			In_port[i] = snd_seq_create_simple_port(Seq_handle, somename,SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE,SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
			if(In_port[i] < 0)
				BPPrintMessage(0,odError,"=> Failed to create input port %d. %s\n", i,snd_strerror(In_port[i]));
			}

		rtMIDI = 0; // It will be reset to 1 if at least an output is connected

		// Inputs: by name and client:port, by name, by client:port, then by default
		for(pass = 0; pass < 4; pass++) {
			for(index = 0; index < MaxInputPorts; index++) {
				if(busyinput[index] || In_port[index] < 0) continue;
				if(pass >= 2 && KeepUnconnected(TRUE,index)) continue; // 2026-12-20
				if(pass < 2 && MIDIinputname[index][0] == '\0') continue;
				if(pass != 1 && pass < 3 && MIDIinput[index] < 0) continue;
				if(AlsaFindPort(TRUE,index,pass,busyinput,&client,&port_id,name) != OK) continue;
				if((result = snd_seq_connect_from(Seq_handle, In_port[index], client, port_id)) < 0)
					BPPrintMessage(0,odError,"=> Error connecting MIDI input %d:%d « %s »: %s\n",client,port_id,name,snd_strerror(result));
				BPPrintMessage(0,odInfo,"MIDI input = %d:%d « %s » 👉 %s\n",client,port_id,name,how[pass]);
				if(MIDIinput[index] != client || MIDIinputport[index] != port_id) fixed = 1;
				if(strcmp(MIDIinputname[index],name) != 0) changed = 1;
				MIDIinput[index] = client;
				MIDIinputport[index] = port_id;
				strcpy(MIDIinputname[index],name);
				busyinput[index] = 1;
				if(!Interactive) BPPrintMessage(0,odInfo,"MIDI input %d:%d makes BP3 interactive\n",client,port_id);
				Interactive = TRUE;
				}
			}
		for(index = 0; index < MaxInputPorts; index++)
			if(!busyinput[index] && !MIDIinputMissing[index]) BPPrintMessage(0,odError,"=> No port is available for MIDI input « %s »\n",MIDIinputname[index]);

		// Outputs: by name and client:port, by name, by client:port, then by default
		for(pass = 0; pass < 4; pass++) {
			for(index = 0; index < MaxOutputPorts; index++) {
				if(busyoutput[index] || Out_port[index] < 0) continue;
				if(pass >= 2 && KeepUnconnected(FALSE,index)) continue; // 2026-12-20
				if(pass < 2 && MIDIoutputname[index][0] == '\0') continue;
				if(pass != 1 && pass < 3 && MIDIoutput[index] < 0) continue;
				if(AlsaFindPort(FALSE,index,pass,busyoutput,&client,&port_id,name) != OK) continue;
				if((result = snd_seq_connect_to(Seq_handle, Out_port[index], client, port_id)) < 0) {
					BPPrintMessage(0,odError,"=> Error connecting to MIDI output %d:%d « %s »: %s\n",client,port_id,name,snd_strerror(result));
					return ABORT;
					}
				BPPrintMessage(0,odInfo,"MIDI output = %d:%d « %s » 👉 %s\n",client,port_id,name,how[pass]);
				if(MIDIoutput[index] != client || MIDIoutputport[index] != port_id) fixed = 1;
				if(strcmp(MIDIoutputname[index],name) != 0) changed = 1;
				MIDIoutput[index] = client;
				MIDIoutputport[index] = port_id;
				strcpy(MIDIoutputname[index],name);
				busyoutput[index] = 1;
				rtMIDI = 1;
				}
			}
		for(index = 0; index < MaxOutputPorts; index++)
			if(!busyoutput[index] && !MIDIoutputMissing[index]) BPPrintMessage(0,odError,"=> No port is available for MIDI output « %s »\n",MIDIoutputname[index]);
		if(CsoundRT && !rtMIDI) // 2026-12-20 Inputs connected while the outputs named are not
			for(index = 0; index < MaxInputPorts; index++) if(busyinput[index]) rtMIDI = 1;

		// Set non-blocking mode using snd_seq_nonblock()
		if(Interactive) snd_seq_nonblock(Seq_handle, 1);  // 1 turns on non-blocking mode

		// Suggest more options
		AlsaListMorePorts(FALSE,busyoutput);
		AlsaListMorePorts(TRUE,busyinput);
    #endif
	for(index = 0; index < MaxOutputPorts && index < MAXPORTS; index++)
		if(MIDIoutputMissing[index]) BPPrintMessage(0,odInfo,"👉 MIDI output « %s » is not connected: it is not used in this performance\n",MIDIoutputname[index]);
	for(index = 0; index < MaxInputPorts && index < MAXPORTS; index++)
		if(MIDIinputMissing[index]) BPPrintMessage(0,odInfo,"👉 MIDI input « %s » is not connected: it is not used in this performance\n",MIDIinputname[index]);
	if(rtMIDI) {
		save_midisetup();
		if(changed || fixed) {
			strcpy(filename,Midiportfilename);
			strcat(filename,"_refresh");
			ptr = my_fopen(1,filename,"w");
			fputs("refresh this midiport!\n",ptr);
			my_fclose(ptr);
			}
		if(fixed) BPPrintMessage(0,odInfo,"🎹 Number(s) of MIDI input or/and output changed and will be updated when saving the page of your project\n\n");
		if(changed) BPPrintMessage(0,odInfo,"=> 🎹 Name(s) of MIDI input or/and output changed and will be updated when saving the page of your project\n\n");
	//  Panic = TRUE; return(ABORT);
		}
	return(OK);
	}

// CLOSE MIDI SYSTEM

void closeMIDISystem() {
	BPPrintMessage(0,odInfo,"Closing MIDI system\n");
	int index,port;
    #if defined(_WIN64)
		// Windows MIDI cleanup
		BPPrintMessage(0,odInfo,"Closing Windows MIDI system\n");
		for(index = 0; index < MAXPORTS; index++) {
			port = MIDIoutput[index];
			if(hMIDIout[port] != NULL) {
				midiOutClose(hMIDIout[port]);  // Close the MIDI output device
				hMIDIout[port] = NULL;         // Reset the handle to NULL after closing
				}
			port = MIDIinput[index];
			if(hMIDIin[port] != NULL) {
				midiInStop(hMIDIin[port]);
				midiInReset(hMIDIin[port]); // 2026-12-17 Returns the SysEx buffer, which must be unprepared before closing
				WinSysExBuffer(port,FALSE);
				midiInClose(hMIDIin[port]);
				hMIDIin[port] = NULL;
				}
			}
    #elif defined(__APPLE__)
		// MacOS MIDI cleanup
		MIDIClientDispose(MIDIoutputClient);
		MIDIClientDispose(MIDIinputClient);
		MIDIPortDispose(MIDIoutPort);
		for(index = 0; index < MAXPORTS; index++) {
			if(sourceIndices[index] != NULL) {
				free(sourceIndices[index]);
				sourceIndices[index] = NULL;
				}
			if(MIDIinPort[index] >= 0) MIDIPortDispose(MIDIinPort[index]);
			}
    #elif defined(__linux__)
	if(Seq_handle != NULL) {
		snd_seq_query_subscribe_t *query;
		const snd_seq_addr_t *sender;
		const snd_seq_addr_t *dest;

		snd_seq_drain_output(Seq_handle);

		WaitABit(1000); // Sleep for 1000 milliseconds
		snd_seq_query_subscribe_alloca(&query);

		// Set to read all subscribers of our client
 /*       snd_seq_query_subscribe_set_root(query, snd_seq_client_id(Seq_handle));
		snd_seq_query_subscribe_set_type(query, SND_SEQ_QUERY_SUBS_READ);
		snd_seq_query_subscribe_set_index(query, 0); */

		while (snd_seq_query_port_subscribers(Seq_handle, query) == 0) {
			sender = snd_seq_port_subscribe_get_sender((const snd_seq_port_subscribe_t *)query);
			dest = snd_seq_port_subscribe_get_dest((const snd_seq_port_subscribe_t *)query);
			int my_port = 0; // You need to determine which of your ports is connected

			// Disconnect each subscriber
			fprintf(stderr, "Disconnecting from sender client %d, port %d at my port %d\n",
					sender->client, sender->port, my_port);
			fprintf(stderr, "Disconnecting to dest client %d, port %d from my port %d\n",
					dest->client, dest->port, my_port);
			if(snd_seq_disconnect_from(Seq_handle, my_port, sender->client, sender->port) < 0 ||
				snd_seq_disconnect_to(Seq_handle, my_port, dest->client, dest->port) < 0) {
				fprintf(stderr, "Error disconnecting\n");
				}

			// Move to the next subscription
			snd_seq_query_subscribe_set_index(query, snd_seq_query_subscribe_get_index(query) + 1);
			}

		// Close the sequencer handle
		snd_seq_close(Seq_handle);
		Seq_handle = NULL;
		}
    #endif
	}


// RECEIVE MIDI EVENTS

#if defined(_WIN64)
    // Placeholder for Windows MIDI input callback
	void CALLBACK MyMIDIInProc(HMIDIIN hMidiIn, UINT wMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2) {
		MIDIHDR *midiHdr;
		MIDI_Event e;
		static MIDI_Event last_e = {0, 0, 0};
		int index, type, status, i_scale;
		static int last_index = -1;
		static int already = 0;
		int length = 3;
		// Find index of this MIDI input
		for (index = 0; index < MaxInputPorts; index++) {
			if(index < MAXPORTS && MIDIinputMissing[index]) continue;
			if(hMIDIin[MIDIinput[index]] == hMidiIn) break;
			}
		if(index >= MaxInputPorts) {
		//      if(trace_all_interactions) BPPrintMessage(0,odError, "=> Error index in MyMIDIInProc() for event #%d\n",wMsg);
			return;
			}
		// if(trace_all_interactions) BPPrintMessage(0,odInfo, "OK %d index = %d\n",(int)wMsg,index);
		switch (wMsg) {
			case MIM_ERROR:
			case MIM_LONGERROR:
			case MIM_OPEN:
			case MIM_CLOSE:
				break;
			case MIM_DATA:
				status = e.status = dwParam1;
				e.data1 = e.data2 = 0;
				if(AcceptEvent(status, index)) {
					if(status == TimingClock || status == ActiveSensing) break;
					if(status > TimingClock) {
						if(trace_all_interactions) BPPrintMessage(0,odInfo, "+ Received: %d\n",status);
						// These are real-time messages that can be processed immediately
						unsigned char midiData[1] = {status};
						MIDIPacket packet = {
							.data = midiData,
							.length = 1,
							.timestamp = dwParam2
							};
						HandleInputEvent(&packet, &e, index);
						if(PassInEvent(status, index)) {
							sendMIDIEvent(-1,0,INmidi,0,midiData, 1, 0); // Note: timestamp is not used here
							}
						}
					else {
						// MIDI Short Message received, dwParam1 is the MIDI data, dwParam2 is the timestamp
			// if(trace_all_interactions) BPPrintMessage(0,odInfo, "+++ Received: %d\n",status);
						e.status = (unsigned char)(dwParam1 & 0xFF);
						e.data1 = (unsigned char)((dwParam1 >> 8) & 0xFF);
						e.data2 = (unsigned char)((dwParam1 >> 16) & 0xFF);
						type = e.status & 0xF0;
						unsigned char midiData[3] = {e.status, e.data1, e.data2};
						MIDIPacket packet = {
							.data = midiData,
							.length = 3,
							.timestamp = dwParam2 // Use dwParam2 as timestamp
							};
					 //   BPPrintMessage(0,odInfo, "status = %d, type = %d\n",e.status,type);
						HandleInputEvent(&packet, &e, index);
						if(PassInEvent(type, index)) {
							switch (type) {
								case NoteOn:
								case NoteOff:
								case ControlChange:
								case PitchBend:
									e.type = NORMAL_EVENT;
									length = 3;
									break;
								case ProgramChange:
								case ChannelPressure:
									e.type = TWO_BYTE_EVENT;
									length = 2;
									break;
								}
							switch (type) {
								case NoteOn:
								case NoteOff:
								case ControlChange:
								case PitchBend:
									// Check for duplicate events to stop bouncing
									if(e.status == last_e.status && e.data1 == last_e.data1 && e.data2 == last_e.data2 && index == last_index) {
										if(already < 10) {
											BPPrintMessage(0,odError, "=> Duplicate event detected, skipping:\n");
											BPPrintMessage(0,odError, "➡ Event Type = %d, Data1 = %d, Data2 = %d\n", e.status, e.data1, e.data2);
											}
										already++;
										return;
										}
									last_e = e;
									last_index = index;
									break;
								default:
									// Handle system real-time messages or others here
									break;
								}
							}
						i_scale = FindScale(DefaultScaleParam);
						if(length == 2) { // Added 2024-09-18
							midiData[2] = midiData[1];
							midiData[1] = 0;
							}
				//      BPPrintMessage(0,odInfo, "@@ sendMIDIEvent %d %d %d, length %d\n",midiData[0],midiData[1],midiData[2],length);
						sendMIDIEvent(-1,i_scale,INmidi,0,midiData,length,0);
						// We send the event to sendMIDIEvent even if PassInEvent is not true, because we may 
						// need to record it in the capture file.
						}
					}
				break;
			case MIM_LONGDATA:
				// MIDI Sysex or Long Message received, dwParam1 points to a MIDIHDR structure
				midiHdr = (MIDIHDR *)dwParam1;
				// Handle SysEx or long messages
				// 2026-12-17 e.g. the positions of the faders of the controller (ControllerSysExReceived(), PadGroups.c). The buffer is given back to the input,
				// except when it is returned by midiInReset() (closing): then nothing was recorded
				if(midiHdr != NULL && midiHdr->dwBytesRecorded > 0) {
					ControllerSysExBytes((const unsigned char*) midiHdr->lpData,(int) midiHdr->dwBytesRecorded,index);
					midiHdr->dwBytesRecorded = 0;
					midiInAddBuffer(hMidiIn,midiHdr,sizeof(MIDIHDR));
					}
				break;
			}
		return;
		}
#endif

#if defined(__APPLE__)
    // Placeholder for MacOS MIDI input
	static void MyMIDIReadProc(const MIDIPacketList* packetList, void* readProcRefCon, void* srcConnRefCon) {
		(void)readProcRefCon;  // Unused parameter. This is necessary in order to avoid warnings.
		MIDIPacket* packet;
		MIDI_Event e;
		static MIDI_Event last_e = {0, 0, 0};
		int index, status, i_scale;
		static int last_index = -1;
		static int already = 0;
		packet = (MIDIPacket*) &packetList->packet[0];
		if(!srcConnRefCon) {
			BPPrintMessage(0,odError,"=> Received NULL srcConnRefCon\n");
			return;
			}
		index = *(int*)srcConnRefCon;
	//   BPPrintMessage(0,odInfo,"sourceIndex = %d\n",index);
		if(packet == NULL) {
			BPPrintMessage(0,odError,"=> No packets received\n");
			return;  // Early exit if packet is NULL
			}
		for(unsigned int i = 0; i < packetList->numPackets; i++) {
			if(ControllerSysExBytes((const unsigned char*) packet->data,(int) packet->length,index)) {
				// 2026-12-17 SysEx, e.g. the positions of the faders of the controller (PadGroups.c). 2026-12-18 Also its continuation packets
				}
			else if(packet->length > 0 && packet->data[0] < 0x80) {
				// 2026-12-18 Data bytes without a status byte (e.g. a piece of a SysEx message not recognised): not a MIDI message
				}
			else if(AcceptEvent(ByteToInt(packet->data[0]),index)) {
				HandleInputEvent(packet,&e,index);
				if(PassInEvent(ByteToInt(packet->data[0]),index)) {
					status = e.status & 0xF0;
				//   BPPrintMessage(0,odInfo, "@@ INPUT %d %d %d size %d\n",e.status,e.data1,e.data2,packet->length);
					// Check for duplicate events to stop bouncing
					if(status == NoteOn || status == NoteOff) {
						if(e.status == last_e.status && e.data1 == last_e.data1 && e.data2 == last_e.data2 && index == last_index) {
							if(trace_all_interactions) already = 0;
							if(already < 10) {
								BPPrintMessage(0,odError, "=> Duplicate event detected, skipping:\n");
								BPPrintMessage(0,odError, "➡ Note = %d velocity = %d\n", e.data1, e.data2);
								}
							already++;
							return;
							}
						last_e = e;
						last_index = index;
						}
					}
				i_scale = FindScale(DefaultScaleParam);
				if(packet->length == 2) {
					packet->data[2] = packet->data[1];
					packet->data[1] = 0;
					}
				sendMIDIEvent(-1,i_scale,INmidi,0,(unsigned char*) packet->data,packet->length,0);
				// We send the event to sendMIDIEvent even if PassInEvent is not true, because we may 
				// need to record it in the capture file.
				}
			packet = MIDIPacketNext(packet); // Move to the next packet
			}
		return;
		}
#endif

#if defined(__linux__)
	void MyAlsaMidiInProc(snd_seq_event_t* ev) {
		MIDI_Event e;
		MIDIPacket packet;
		int index, i_scale, midiData[3];
		static int already = 0;
	//    static snd_seq_event_t* lastEvent = NULL;
		static int lastnote = -1;
		static int lastvel = -1;
		static int lastClient = -1;
		if(!ev) {
			BPPrintMessage(0,odError,"=> Invalid event pointer passed to MyAlsaMidiInProc()\n");
			return;
			}
		int source_port = ev->source.port;  // ALSA event source port
		int source_client = ev->source.client;

	 //   BPPrintMessage(0,odInfo,"Processing Event: %p source %d port %d\n",ev,source_client,source_port);
		for(index = 0; index < MaxInputPorts; index++) // 2026-12-03: client and port
			if(!(index < MAXPORTS && MIDIinputMissing[index]) && MIDIinput[index] == source_client && (MIDIinputport[index] < 0 || MIDIinputport[index] == source_port)) break;
		if(index >= MaxInputPorts) goto SORTIE;
		unsigned char data_buffer[256];  // Adjust size as needed, especially for SysEx events
		packet.data = data_buffer;
		packet.timestamp = ev->time.time.tv_sec * 1000000000L + ev->time.time.tv_nsec;
		switch (ev->type) {
			case SND_SEQ_EVENT_NOTEON:
				e.status = 0x90 | (ev->data.note.channel & 0x0F);  // Note On command with channel
				e.data1 = ev->data.note.note;  // Note value
				e.data2 = ev->data.note.velocity;  // Velocity
				packet.length = 3;
				packet.data[0] = e.status;
				packet.data[1] = e.data1;
				packet.data[2] = e.data2;
				//  if(TraceMIDIinteraction && AcceptEvent(e.status, index)) BPPrintMessage(0,odInfo,"👉 Received NoteOn %d velocity %d, client %d\n",e.data1,e.data2,source_client);
				break;
			case SND_SEQ_EVENT_NOTEOFF:
				e.status = 0x80 | (ev->data.note.channel & 0x0F);  // Note Off command with channel
				e.data1 = ev->data.note.note;  // Note value
				e.data2 = ev->data.note.velocity;  // Velocity
				packet.length = 3;
				packet.data[0] = e.status;
				packet.data[1] = e.data1;
				packet.data[2] = e.data2;
				break;
			case SND_SEQ_EVENT_CONTROLLER:
				e.status = 0xB0 | (ev->data.control.channel & 0x0F);  // Control Change command with channel
				e.data1 = ev->data.control.param;  // Controller number
				e.data2 = ev->data.control.value;  // Controller value
				packet.length = 3;  // Common MIDI messages are 3 bytes
				packet.data[0] = e.status;
				packet.data[1] = e.data1;
				packet.data[2] = e.data2;
				break;
			case SND_SEQ_EVENT_PITCHBEND:
				e.status = 0xE0 | (ev->data.control.channel & 0x0F);  // Pitch Bend Change command with channel
				e.data1 = ev->data.control.value & 0x7F;  // LSB (7 bits)
				e.data2 = (ev->data.control.value >> 7) & 0x7F;  // MSB (7 bits)
				packet.length = 3;  // Common MIDI messages are 3 bytes
				packet.data[0] = e.status;
				packet.data[1] = e.data1;
				packet.data[2] = e.data2;
				break;
			case SND_SEQ_EVENT_KEYPRESS:
				e.status = 0xA0 | (ev->data.note.channel & 0x0F);  // Polyphonic Key Pressure with channel
				e.data1 = ev->data.note.note;  // Note number
				e.data2 = ev->data.note.velocity;  // Pressure amount
				packet.length = 3;
				packet.data[0] = e.status;
				packet.data[1] = e.data1;
				packet.data[2] = e.data2;
				break;
			case SND_SEQ_EVENT_CHANPRESS:
				e.status = 0xD0 | (ev->data.control.channel & 0x0F);  // Channel Pressure with channel
				e.data1 = ev->data.control.value;  // Pressure amount
				packet.length = 2;  // Channel Pressure messages are 2 bytes
				packet.data[0] = e.status;
				packet.data[2] = e.data1; // Changed to 2, 2024-09-18
				break;
			case SND_SEQ_EVENT_PGMCHANGE:
				e.status = 0xC0 | (ev->data.control.channel & 0x0F);  // Program Change with channel
				e.data1 = ev->data.control.value;  // Program number
				packet.length = 2;  // Program Change messages are 2 bytes
				packet.data[0] = e.status;
				packet.data[2] = e.data1; // Changed to 2, 2024-09-18
				break;
			case SND_SEQ_EVENT_START:
				e.status = 0xFA;  // Start command (250)
				packet.length = 1;
				packet.data[0] = e.status;
				if(TraceMIDIinteraction && AcceptEvent(e.status, index)) BPPrintMessage(0,odInfo,"👉 Received START\n");
				break;
			case SND_SEQ_EVENT_CONTINUE:
				e.status = 0xFB;  // Continue command (251)
				packet.length = 1;
				packet.data[0] = e.status;
				if(TraceMIDIinteraction && AcceptEvent(e.status, index)) BPPrintMessage(0,odInfo,"👉 Received CONTINUE\n");
				break;
			case SND_SEQ_EVENT_STOP:
				e.status = 0xFC;  // Stop command (252) 
				packet.length = 1;
				packet.data[0] = e.status;
				if(TraceMIDIinteraction && AcceptEvent(e.status, index)) BPPrintMessage(0,odInfo,"👉 Received STOP\n");
				break;
			case SND_SEQ_EVENT_SYSEX:
				// 2026-12-17 e.g. the positions of the faders of the controller (ControllerSysExReceived(), PadGroups.c)
				ControllerSysExBytes((const unsigned char*) ev->data.ext.ptr,(int) ev->data.ext.len,index);
				goto SORTIE;
			case SND_SEQ_EVENT_SENSING:
				e.status = 0xFE;  // Active Sensing
				packet.length = 1;
				packet.data[0] = e.status;
				break;
			// Add more cases here for different types of MIDI messages
			default:
				// Handle other types of messages or ignore them
				goto SORTIE;
			}
		if(AcceptEvent(e.status, index)) {
	//         BPPrintMessage(0,odInfo, "Received client = %d, status = %d, data1 = %d, data2 = %d\n", source_client, e.status, e.data1, e.data2);
			HandleInputEvent(&packet,&e,index);
			if(PassInEvent(e.status, index)) {
				// Check for duplicate events to stop bouncing
				if(FALSE && ev->type == SND_SEQ_EVENT_NOTEON) { // Needs to be checked with da.tryReceive
					if(ev->data.note.note == lastnote &&
				ev->data.note.velocity == lastvel && source_client == lastClient) {
						if(trace_all_interactions) already = 0;
						if(already < 10) {
							BPPrintMessage(0,odError,"=> Duplicate event detected, skipping:\n");
							BPPrintMessage(0,odError,"➡ Note = %d velocity = %d, client = %d\n",ev->data.note.note,ev->data.note.velocity,lastClient);
							}
						already++;
						goto SORTIE;
						}
					lastnote = ev->data.note.note;
					lastvel = ev->data.note.velocity;
					lastClient = source_client;
					}
				if(trace_all_interactions) 
					BPPrintMessage(0,odInfo, "Forwarding client = %d, status = %d, data1 = %d, data2 = %d, ev = %p\n", source_client, e.status, e.data1, e.data2,ev);
				}
			i_scale = FindScale(DefaultScaleParam);
			sendMIDIEvent(-1,i_scale,INmidi,0,packet.data, packet.length, packet.timestamp);
			// We send the event to sendMIDIEvent even if PassInEvent is not true, because we may 
			// need to record it in the capture file.
			}
	SORTIE:
		snd_seq_free_event(ev);
		return;
		}
#endif


// LISTEN TO EVENTS

int ListenToEvents() {
	int r = OK;
	if(EmergencyExit || Panic) return ABORT;
	CheckSpaceBar(); // _script(Wait for Space)
	CheckWaitEnd(); // Other waits, see ShowWait()
	ShowInteractionReceived(); // Messages received from the MIDI input, see InteractionReceived()
	ShowInstrumentsSelected(); // 2026-12-22 Instruments played in real-time Csound, SuperCollider and OSC (CsoundRealTime.c)
	OSCInputPoll(); // 2026-12-19 OSC input and replies of SuperCollider (OSCInput.c) - Claude
	if(!Interactive) return r;
    #if defined(__linux__)
		snd_seq_event_t* ev = NULL;
		int result;
		if(Seq_handle == NULL) return r; // 2026-12-19 Interactive by OSC input only, without real-time MIDI
		if((result = snd_seq_event_input(Seq_handle, &ev)) >= 0) {
			if(ev == NULL) {
				return r;  // Skip this iteration if the event is NULL
				}
			MyAlsaMidiInProc(ev);  // Process the event
			snd_seq_free_event(ev); // Free the event data structure
			}
		if(result == -EAGAIN) return r;  // No events to process, just return
		if(result < 0) {
			BPPrintMessage(0,odError, "=> Error reading MIDI event: %s\n", snd_strerror(result));
			return ABORT;  // Return error if it's not just an empty queue
			}
    #endif
	return r;
	}

// 2026-12-17 A SysEx message sent to the controller outputs (ControllerOutput[], see PadGroups.c), e.g. the request of the positions of the faders
static int SysExPart = 0; // 2027-01-01 If > 0, only the outputs whose filter accepts this part receive the message (SendSysExToPart())

static int SysExSkipsOutput(int index,int controllers) {
	if(SysExPart > 0 && SysExPart <= MAXPARTS && MIDIpartFilter[index][SysExPart - 1] == '0') return(TRUE);
	if(MIDIoutputMissing[index]) return(TRUE);
	if(controllers == TRUE) return(!ControllerOutput[index]);
	if(PadLightOutput[index]) return(TRUE);
	return(controllers == FILTERED_OUTPUTS && !PassOutEvent(SystemExclusive,index));
	}

int SendSysExToOutputs(unsigned char* data,int length,int controllers) {
	// To the controllers or, if 'controllers' is FALSE, to the other outputs (2026-12-29, MIDI Show Control, see DMX.c), i.e. all those that don't
	// light pads. With FILTERED_OUTPUTS, only to those whose filter accepts SysEx messages (2026-12-30, SendMIDIstream()). Returns the number of outputs
	int index, n = 0;
	if(data == NULL || length < 2) return(0);
    #if defined(__APPLE__)
		Byte buffer[512];
		MIDIPacketList* packetList = (MIDIPacketList*) buffer;
		MIDIPacket* packet = MIDIPacketListInit(packetList);
		packet = MIDIPacketListAdd(packetList,sizeof(buffer),packet,0,(ByteCount) length,(const Byte*) data);
		if(packet == NULL) return(0);
		for(index = 0; index < MaxOutputPorts && index < MAXPORTS; index++) {
			if(SysExSkipsOutput(index,controllers)) continue;
			MIDISend(MIDIoutPort,MIDIoutputdestination[index],packetList);
			n++;
			}
    #endif
    #if defined(_WIN64)
		for(index = 0; index < MaxOutputPorts && index < MAXPORTS; index++) {
			MIDIHDR midiHdr;
			HMIDIOUT h;
			int t;
			if(SysExSkipsOutput(index,controllers) || (h = hMIDIout[MIDIoutput[index]]) == NULL) continue;
			memset(&midiHdr,0,sizeof(MIDIHDR));
			midiHdr.lpData = (LPSTR) data;
			midiHdr.dwBufferLength = midiHdr.dwBytesRecorded = length;
			if(midiOutPrepareHeader(h,&midiHdr,sizeof(MIDIHDR)) != MMSYSERR_NOERROR) continue;
			if(midiOutLongMsg(h,&midiHdr,sizeof(MIDIHDR)) == MMSYSERR_NOERROR) n++;
			for(t = 0; t < 100 && midiOutUnprepareHeader(h,&midiHdr,sizeof(MIDIHDR)) == MIDIERR_STILLPLAYING; t++) Sleep(1);
			}
    #endif
    #if defined(__linux__)
		if(Seq_handle == NULL) return(0);
		for(index = 0; index < MaxOutputPorts && index < MAXPORTS; index++) {
			snd_seq_event_t ev;
			if(SysExSkipsOutput(index,controllers) || Out_port[index] < 0) continue;
			snd_seq_ev_clear(&ev);
			snd_seq_ev_set_subs(&ev);
			snd_seq_ev_set_direct(&ev);
			snd_seq_ev_set_sysex(&ev,length,data);
			snd_seq_ev_set_source(&ev,Out_port[index]);
			if(snd_seq_event_output(Seq_handle,&ev) >= 0) n++;
			}
		snd_seq_drain_output(Seq_handle);
    #endif
	return(n);
	}

int SendSysExToPart(unsigned char* data,int length,int part) {
	// 2027-01-01 Sound of a synthesizer (SynthSound.c): to the outputs playing this part, or to all outputs if 'part' is 0. Returns the number of outputs
	int n;
	SysExPart = part;
	n = SendSysExToOutputs(data,length,FALSE);
	SysExPart = 0;
	return(n);
	}

int SysExGoesToPart(int index,int part) {
	// 2027-01-01 TRUE if this output receives the messages sent by SendSysExToPart()
	int skip;
	SysExPart = part;
	skip = SysExSkipsOutput(index,FALSE);
	SysExPart = 0;
	return(!skip);
	}

void SendSysExToControllers(unsigned char* data,int length) {
	SendSysExToOutputs(data,length,TRUE);
	return;
	}

// SEND MIDI EVENTS

void sendMIDIEvent(int kcurrentinstance,int i_scale,int direction,int blockkey,unsigned char* midiData,int dataSize,long time) {
	// This is real time, unlike SendToDriver() which sends events to eventStack
	// Here we deal with both output and input events (see "direction") even if the latter are not sent to the output because PassInEvent() is not true.
	int key,this_note,status,value,improvize,index,channel,part,sensitivity,channel_org,capture,note2_done,ctrl2_done,pb2_done, press2_done;
	unsigned long clocktime;
	UInt64 time_now;
	int correction = 0;
	int tickfallback = FALSE, programchange = FALSE;
	// 2026-12-17 Lights of the pads of a group (PadGroups.c): only to the outputs of the lights (PadLightOutput[]), which receive nothing else
	int lightonly = (kcurrentinstance == PAD_LIGHT_INSTANCE);
	if(lightonly && direction == OUTmidi && dataSize == 3) PadLightToOSC(midiData[0] & 0x0F,midiData[1],midiData[2]); // 2026-12-20 Also by OSC (TouchOSC)
	status = midiData[0];
	unsigned int pitchBendValue;
	unsigned char pitchBendLSB, pitchBendMSB;
	unsigned char midiData2[3];
	char this_key[100];
	strcpy(this_key,"");
	channel = capture = key = -1;
	if(kcurrentinstance > 0 && kcurrentinstance < MaxObjects) {
	//    BPPrintMessage(1,odInfo,"kcurrentinstance = %d MaxObjects = %ld\n",kcurrentinstance,(long)MaxObjects);
		part = (*p_Instance)[kcurrentinstance].part;
		}
	else part = 0;
	if(dataSize == 3 || dataSize == 2) {
		status &= 0xF0;
		if(dataSize == 3) key = midiData[1];
		else key = 0;
		value = midiData[2];
		channel = channel_org = midiData[0] & 0x0F;
		// 2026-11-25 Ticks of a time base go to the outputs whose channel filter accepts their channel. If none does, they go to the first output:
		// the filters were set for the channels of the music, e.g. channel 1 only, which silenced ticks on channel 10
		if(kcurrentinstance == TB_TICK_INSTANCE && !MIDImicrotonality && channel >= 0 && channel < MAXCHAN) {
			tickfallback = TRUE;
			for(index = 0; index < MaxOutputPorts; index++)
				if(MIDIchannelFilter[index][channel] != '0') tickfallback = FALSE;
			}
		// 2026-12-04 "IN Mute ON": notes are not sent until "IN Mute OFF" (NoteOffs are, so that no note is left on) - fixed by Claude
		if(Mute && !lightonly && direction == OUTmidi && status == NoteOn && value > 0) return;
		programchange = (status == ProgramChange && !lightonly && direction == OUTmidi); // 2026-12-31 The sound loaded in the synthesizer is kept (SynthSound.c)
	//    BPPrintMessage(1,odInfo,"@ key %d, part %d, value = %d\n",key,part,value);
		PrintThisNote(i_scale,key,0,-1,this_key);
		//  BPPrintMessage(0,odInfo,"§§ sendMIDIEvent %d %d %d, channel %d, i_scale = %d\n",midiData[0],midiData[1],midiData[2],(channel + 1),i_scale);
		//  BPPrintMessage(0,odInfo,"§§ Note %d channel %d i_scale = %d\n",key,channel,i_scale);
		// note 11 (microtonality)
		if(MIDImicrotonality && (status == NoteOn || status == NoteOff) && i_scale <= NumberScales && i_scale > 0 && direction == INmidi) {
			// This is only used for input events because microtonal corrections are done by SendToDriver() otherwise.
			int numnotes = (*Scale)[i_scale].numnotes;
			int basekey = (*Scale)[i_scale].basekey;
			if(basekey != C4key) {
				key += basekey - C4key;
				midiData[1] = key;
				}
			if(key < 0 || key >= MAXKEY) return;
			channel = AssignUniqueChannel(status,key,value,i_scale,(int) DEFTPITCHBEND,time);
			if(channel < 1) { // Added 2025-01-07
				if(SaidChannel < 5) {
					BPPrintMessage(1,odInfo,"=> No channel available for key #%d vel = %d in sendMIDIEvent()",key,value);
					if(SaidChannel == 4) BPPrintMessage(0,odInfo,"\n➡ Maybe more similar errors...\n");
					BPPrintMessage(1,odInfo,"\n");
					SaidChannel++;
					}
				channel = 0;
				}
			if(status == NoteOff || (status == NoteOn && value == 0)) {
				if(MPEold_note[channel] == key) key = midiData[1] = MPEnew_note[channel];
				MPEold_note[channel] = MPEnew_note[channel] = -1;
				}
			// BPPrintMessage(0,odInfo,"§§ Note %d velocity %d channel %d i_scale = %d\n",key,value,channel,i_scale);
			midiData[0] = status + channel;
			if(status == NoteOn && value > 0) {
				if(blockkey == 0) blockkey = DefaultBlockKey;
				correction = (*(*Scale)[i_scale].deviation)[key] + (*(*Scale)[i_scale].blockkey_shift)[blockkey];
				// With a pitch bend sensitivity of 2 semitones, the entire pitch bend range (14-bit) will correspond to ± 2 semitones.
				// The 14-bit range is 16384 values (from 0 to 16383), with 8192 being the center (no pitch bend). Therefore, 2 semitones = 200 cents corresponds to 8192 units, and 1 cent is 8192 / 200 units
				sensitivity = 2; // semitones
				this_note = key;
				if(correction < -100 || correction >= 100) {
					int new_key = key + floor(correction / 100.);
					if(new_key >= 0 && new_key < MAXKEY) {
						correction -= 100. * (new_key - key);
						MPEold_note[channel] = key;
						key = midiData[1] = new_key;
						MPEnote[channel] = MPEnew_note[channel] = key;
						}
					else {
						BPPrintMessage(0,odError,"=> Microtonality pitchbender out of range ± 200 cents: %d cents, key #%d, can't be processed\n",correction,key);
						correction = 0;
						}
					}
				if(TraceMicrotonality) {
					BPPrintMessage(0,odInfo,"§ key %d chan %d, scale #%d ",this_note,(channel+1),i_scale);
					if(key != this_note)
						BPPrintMessage(0,odInfo,"-> key %d ",key);
					BPPrintMessage(0,odInfo,"corr %d cents\n",correction);
					}
				if(correction != 0) {
					pitchBendValue = DEFTPITCHBEND + (int)(correction * (0.01 * DEFTPITCHBEND / sensitivity));
					pitchBendLSB = pitchBendValue & 0x7F; // Lower 7 bits
					pitchBendMSB = (pitchBendValue >> 7) & 0x7F; // Upper 7 bits
					midiData2[0] = PitchBend + channel; // In fact, channel = 0 (input event)
					midiData2[1] = pitchBendLSB;  // Pitch Bend LSB
					midiData2[2] = pitchBendMSB;  // Pitch Bend MSB
			//      BPPrintMessage(0,odInfo,"• pitchBendValue channel %d: %d = %d %d %d\n",channel,pitchBendValue,(int)midiData2[0],(int)midiData2[1],(int)midiData2[2]);
					sendMIDIEvent(INPUT_BEND_INSTANCE,0,OUTmidi,0,midiData2,3,time);
					}
				}
			}
		if(test_first_events && direction == OUTmidi && NumEventsWritten < 100) {
			clocktime = getClockTime() - initTime; // microseconds
			if(status == NoteOn || status == NoteOff || status == ControlChange || status == ChannelPressure)
				BPPrintMessage(0,odInfo,"%.3f => %.3f s status = %d, data1 = %d, data2 = %d channel = %d\n",(float)clocktime/1000000,(float)time/1000000,status,key,value,(channel + 1));
			}
		}
	if(NumEventsWritten < LONG_MAX) NumEventsWritten++;
	if(lightonly) goto SEND;
	if(MIDIcapture) { // 2026-05-20
		status = midiData[0] & 0xF0;
		channel = midiData[0] & 0x0F;
		if(status == NoteOn && midiData[2] > 0) { // 2026-12-30 Velocity 0 is a key released: the note was typed twice - fixed by Claude
			PrintThisNote(i_scale,key,0,-1,this_key);
		//    BPPrintMessage(0,odInfo,"%s\n",this_key);
			send_note(this_key);
			}
	//    return; 2026-05-23
		}
	if(CapturePtr != NULL) {
		note2_done = ctrl2_done = pb2_done = press2_done = FALSE;
		status = midiData[0] & 0xF0;
		channel = midiData[0] & 0x0F;
		time_now = getClockTime() ;
		long clocktime = (getClockTime() - initTime - TimeStopped) / 1000L - MIDIsetUpTime; // milliseconds
		clocktime = (long)((float)clocktime / Time_res + 0.5) * Time_res;
		if(ClockInitCapture < 0L) {
			if(kcurrentinstance >= 0 && kcurrentinstance < MaxObjects && (status == NoteOn || status == NoteOff)) {
				ClockInitCapture = clocktime;
			//    BPPrintMessage(0,odInfo,"clocktime = %ld\n",clocktime);
				}
			clocktime = 0;
			}
		else clocktime -= ClockInitCapture;
		// if(trace_capture) BPPrintMessage(0,odInfo,"@ kcurrentinstance = %d, CaptureSource = %d, ClockInitCapture = %d, data %d %d %d\n",kcurrentinstance,CaptureSource,ClockInitCapture,midiData[0],midiData[1],midiData[2]);
		if(kcurrentinstance >= 0 && kcurrentinstance < MaxObjects) { 
			if(kcurrentinstance > 0) capture = (*p_Instance)[kcurrentinstance].capture;
			else capture = CaptureSource;
			if(trace_capture) BPPrintMessage(0,odInfo,"👉👉 kcurrentinstance = %d, CaptureSource = %d, capture = %d, %d %d %d\n",kcurrentinstance,CaptureSource,capture,midiData[0],midiData[1],midiData[2]);
			if(capture >= 0 && capture < 128) {
				CaptureSource = capture;
				if(trace_capture) BPPrintMessage(0,odInfo,"👉 kcurrentinstance = %d, CaptureSource = %d, status %d\n",kcurrentinstance,capture,status);
				if(status == PitchBend)
					correction = (int) calculate_pitchbend_cents(midiData[1],midiData[2]);
				else correction = 0;
				if(CaptureSource > 0) {
					if(MIDImicrotonality && direction == OUTmidi && channel == 0) {
						// Happens with events such as ChannelPressure
						channel = 1; midiData[0]++;
						}
					if(status == PitchBend) {
						fprintf(CapturePtr, "%ld\t\tpitchbend\t%d\t0\t%d\t%d\t%d\t%d\t%d\t%d\tpitch2\n",clocktime,dataSize,part,(int)midiData[0],(int)midiData[1],(int)midiData[2],(channel + 1),correction);
						pb2_done = TRUE;
						}
					else {
						if(status == ChannelPressure) {
							fprintf(CapturePtr, "%ld\t\tpressure\t%d\t0\t%d\t%d\t%d\t0\t%d\t%d\tpress2\n",clocktime,dataSize,part,(int)midiData[0],(int)midiData[2],(channel + 1),correction);
							press2_done = TRUE;
							}
						if(status == NoteOff || (status == NoteOn && midiData[2] == 0)) {
							fprintf(CapturePtr, "%ld\t%s\tNoteOff\t%d\t0\t%d\t%d\t%d\t%d\t%d\t%d\tnote2\n",clocktime,this_key,dataSize,part,(int)midiData[0],(int)midiData[1],(int)midiData[2],(channel + 1),correction);
							note2_done = TRUE;
							}
						else if(status == NoteOn) {
							fprintf(CapturePtr, "%ld\t%s\tNoteOn\t%d\t0\t%d\t%d\t%d\t%d\t%d\t%d\tnote2\n",clocktime,this_key,dataSize,part,(int)midiData[0],(int)midiData[1],(int)midiData[2],(channel + 1),correction);
							note2_done = TRUE;
							}
						else if(status == ControlChange) {
							fprintf(CapturePtr, "%ld\t\tControl\t%d\t0\t%d\t%d\t%d\t%d\t%d\t%d\tctrl2\n",clocktime,dataSize,part,(int)midiData[0],(int)midiData[1],(int)midiData[2],(channel + 1),correction);
							ctrl2_done = TRUE;
							}
						}
					}
				}
			}
		// 2026-12-30 Only events received from the input, and the pitchbends tuning them. Messages sent by BP3 without an instance (controllers reset
		// at the end of the performance, AllNotesOff, ticks of a time base) were recorded as received, and those of channel 1 sent on channel 2 - fixed by Claude
		if((direction == INmidi || kcurrentinstance == INPUT_BEND_INSTANCE) && !pb2_done && !note2_done && !ctrl2_done && !press2_done && CaptureSource > 0) {
			if(!MIDImicrotonality && channel == 0) {
				channel = 1; midiData[0]++;
				}
			if(status == PitchBend) {
				correction = (int) calculate_pitchbend_cents(midiData[1],midiData[2]);
				fprintf(CapturePtr, "%ld\t\tpitchbend\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\tpitch1\n",clocktime,dataSize,CaptureSource,part,(int)midiData[0],(int)midiData[1],(int)midiData[2],(channel + 1),correction);
				}
			else if(status == ChannelPressure) {
				fprintf(CapturePtr, "%ld\t\tpressure\t%d\t%d\t%d\t%d\t%d\t0\t%d\t0\tpress1\n",clocktime,dataSize,CaptureSource,part,(int)midiData[0],(int)midiData[2],(channel + 1));
				}
			else if(status == NoteOff || (status == NoteOn && midiData[2] == 0)) {
				fprintf(CapturePtr, "%ld\t%s\tNoteOff\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t0\tnote1\n",clocktime,this_key,dataSize,CaptureSource,part,(int)midiData[0],(int)midiData[1],(int)midiData[2],(channel + 1));
				}
			else if(status == NoteOn) {
				fprintf(CapturePtr, "%ld\t%s\tNoteOn\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t0\tnote1\n",clocktime,this_key,dataSize,CaptureSource,part,(int)midiData[0],(int)midiData[1],(int)midiData[2],(channel + 1));
				}
			else if(status == ControlChange) {
				// 2026-12-03 part and status were written in the wrong columns - fixed by Claude
				fprintf(CapturePtr, "%ld\t\tControl\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t0\tctrl1\n",clocktime,dataSize,CaptureSource,part,(int)midiData[0],(int)midiData[1],(int)midiData[2],(channel + 1));
				}
			}
		TimeStopped += (getClockTime() - time_now);
		}

	SEND: ;
    #if defined(__APPLE__)
		// MacOS MIDI event sending
		MIDIPacketList packetList;
		MIDIPortRef targetPort;
		MIDIPacket *packet = MIDIPacketListInit(&packetList);
		if(dataSize == 2) {
			midiData[1] = midiData[2];
			midiData[2] = 0;
			}
		if(dataSize == 1) midiData[1] = midiData[2] = 0; // Make it clean, we never know!
		packet = MIDIPacketListAdd(&packetList, sizeof(packetList), packet, mach_absolute_time(), dataSize, midiData);
		targetPort = MIDIoutPort;
		if(packet) {
			for(index = 0; index < MaxOutputPorts; index++) {
				if(index < MAXPORTS && (PadLightOutput[index] != lightonly || MIDIoutputMissing[index])) continue;
				if(lightonly) {
					MIDISend(targetPort, MIDIoutputdestination[index], &packetList);
					continue;
					}
				// Here use filters to decide which port(s) this event should be sent to.
				// note 12 (microtonality)
				if(!tickfallback && !MIDImicrotonality && channel >= 0 && channel < MAXCHAN && MIDIchannelFilter[index][channel] == '0') continue;
				if(tickfallback && index > 0) continue; // Ticks blocked by all channel filters: first output only
				if(part > 0 && MIDIpartFilter[index][part - 1] == '0') continue;
				if(programchange && SynthSoundKeepsProgram(index,midiData[0] & 0x0F)) continue;
				if(!MIDImicrotonality && !PassOutEvent(status,index)) continue;
				if(direction == INmidi && !PassInEvent(status,index)) continue;
				MIDISend(targetPort, MIDIoutputdestination[index], &packetList);
				if(trace_messages) 
					BPPrintMessage(0,odInfo,"Sending MIDI event time = %ld ms, kcurrentinstance = %d, dataSize = %d, data = %ld  %ld %ld, index = %d\n",(long)time/1000L,kcurrentinstance,dataSize,(long)midiData[0],(long)midiData[1],(long)midiData[2],index);
				}
			}
    #endif
    #if defined(_WIN64)
		DWORD message = 0;
		status = midiData[0];
		if(!MIDImicrotonality) channel = -1;  // Default to -1 for messages that do not use channels
		if(dataSize == 1)
			message = midiData[0];
		else if(dataSize == 3) {
	/*        status = midiData[0] & 0xF0;
			channel = midiData[0] & 0x0F; */
			message = midiData[0] | (midiData[1] << 8) | (midiData[2] << 16);
			}
		else if(dataSize == 2) {
			message = midiData[0] | (midiData[2] << 8); // 2024-09-18
			}
		for (index = 0; index < MaxOutputPorts; index++) {
			if(hMIDIout[MIDIoutput[index]] == NULL) continue;
			if(index < MAXPORTS && (PadLightOutput[index] != lightonly || MIDIoutputMissing[index])) continue;
			if(lightonly) {
				midiOutShortMsg(hMIDIout[MIDIoutput[index]], message);
				continue;
				}
 // BPPrintMessage(0,odInfo,"1) MIDI event time = %ld ms, %ld %ld %ld channel = %d\n",(long)time/1000L,(long)midiData[0],(long)midiData[1],(long)midiData[2],channel);
			// note 12 (microtonality)
			if(!MIDImicrotonality && channel >= 0 && channel < MAXCHAN && MIDIchannelFilter[index][channel] == '0') continue;
// BPPrintMessage(0,odInfo,"2) MIDI event time = %ld ms, status = %ld, key %ld, velocity = %ld channel = %d\n",(long)time/1000L,(long)status,(long)key,(long)value,channel);
			if(part > 0 && MIDIpartFilter[index][part - 1] == '0') continue;
				if(programchange && SynthSoundKeepsProgram(index,midiData[0] & 0x0F)) continue;
			if(!MIDImicrotonality && !PassOutEvent(status, index)) continue;
			if(direction == INmidi && !PassInEvent(status,index)) continue;
			if(dataSize <= 3) {
			//    if(trace_all_interactions && dataSize == 3) BPPrintMessage(0,odInfo,"Sending MIDI event time = %ld ms, status = %ld, key %ld, velocity = %ld, output = %d\n",(long)time/1000L,(long)status,(long)key,(long)value,MIDIoutput[index]);
				if(trace_all_interactions && dataSize == 1) BPPrintMessage(0,odInfo,"Sending MIDI event time = %ld ms, status = %ld, ouput = %d\n",(long)time/1000L,(long)status,MIDIoutput[index]);
			   midiOutShortMsg(hMIDIout[MIDIoutput[index]], message);
				}
			else {
				// Handle long messages such as SysEx
				MIDIHDR midiHdr;
				memset(&midiHdr, 0, sizeof(MIDIHDR));
				midiHdr.lpData = (LPSTR)midiData;
				midiHdr.dwBufferLength = dataSize;
				midiHdr.dwBytesRecorded = dataSize;
				midiOutPrepareHeader(hMIDIout[MIDIoutput[index]], &midiHdr, sizeof(MIDIHDR));
				midiOutLongMsg(hMIDIout[MIDIoutput[index]], &midiHdr, sizeof(MIDIHDR));
				midiOutUnprepareHeader(hMIDIout[MIDIoutput[index]], &midiHdr, sizeof(MIDIHDR));
				}
			}
    #endif
    #if defined(__linux__)
		if(Seq_handle == NULL) {
			BPPrintMessage(0,odError,"=> ALSA sequencer has not been initialised\n");
			return;
			}
		char line[1000];
		snd_seq_event_t ev;
		snd_seq_ev_clear(&ev);
		snd_seq_ev_set_subs(&ev);
		snd_seq_ev_set_direct(&ev);
		int bytes_queued;
		 // Set the correct event type
		if(TraceMIDIinteraction) strcpy(Message,"");
		switch (status) {
			case 0x90: // Note On
				if(trace_all_interactions) snprintf(Message,sizeof(Message),"Sending NoteOn %d velocity %d ",key,value);
				snd_seq_ev_set_noteon(&ev, channel, key, value);
				break;
			case 0x80: // Note Off
				if(trace_all_interactions) snprintf(Message,sizeof(Message),"Sending NoteOff %d value %d",key,value);
				snd_seq_ev_set_noteoff(&ev, channel, key, value);
				break;
			case 0xB0: // Control Change
				snd_seq_ev_set_controller(&ev, channel, key, value);
				break;
			case 0xE0:  // Pitch Bend Change
				int bend_value = (value << 7) | key; // Combining MSB and LSB
				snd_seq_ev_set_pitchbend(&ev, channel, bend_value - 8192);
				break;
			case 0xA0: // Key Pressure (Aftertouch)
				snd_seq_ev_set_keypress(&ev, channel, key, value);
				break;
			case 0xD0: // Channel Pressure (Aftertouch)
				snd_seq_ev_set_chanpress(&ev, channel, value);
				break;
			case 0xC0: // Program Change
				snd_seq_ev_set_pgmchange(&ev, channel, value);
				break;
			case 0xFA: // MIDI Start (250)
				snd_seq_ev_set_fixed(&ev);
				ev.type = SND_SEQ_EVENT_START;
				if(TraceMIDIinteraction) snprintf(Message,sizeof(Message),"👉 Sent START");
				break;
			case 0xFB: // MIDI Continue (251)
				snd_seq_ev_set_fixed(&ev);
				ev.type = SND_SEQ_EVENT_CONTINUE;
				if(TraceMIDIinteraction) snprintf(Message,sizeof(Message),"👉 Sent CONTINUE");
				break;
			case 0xFC: // MIDI Stop (252)
				snd_seq_ev_set_fixed(&ev);
				ev.type = SND_SEQ_EVENT_STOP;
				if(TraceMIDIinteraction) snprintf(Message,sizeof(Message),"👉 Sent STOP");
				break;
			case 0xF6: case 0xF8: case 0xFE: case 0xFF: // 2026-12-30 Tune request, timing clock, active sensing, reset (SendMIDIstream()) - by Claude
				snd_seq_ev_set_fixed(&ev);
				ev.type = (status == 0xF6) ? SND_SEQ_EVENT_TUNE_REQUEST : ((status == 0xF8) ? SND_SEQ_EVENT_CLOCK : ((status == 0xFE) ? SND_SEQ_EVENT_SENSING : SND_SEQ_EVENT_RESET));
				if(TraceMIDIinteraction) snprintf(Message,sizeof(Message),"👉 Sent MIDI message %d",(int)status);
				break;
			default:
				if(trace_all_interactions) BPPrintMessage(0,odError,"=> Unsupported MIDI message  %d %d %d\n", status, key, value);
				return;
				break;
			}
		for (int index = 0; index < MaxOutputPorts; index++) {
			// Retrieve the port number for the given client
			int client = MIDIoutput[index];
			if(index < MAXPORTS && (PadLightOutput[index] != lightonly || MIDIoutputMissing[index])) continue;
			if(!lightonly) {
				// note 12 (microtonality)
				if(!tickfallback && !MIDImicrotonality && channel >= 0 && channel < MAXCHAN && MIDIchannelFilter[index][channel] == '0') continue;
				if(tickfallback && index > 0) continue; // Ticks blocked by all channel filters: first output only
				if(part > 0 && MIDIpartFilter[index][part - 1] == '0') continue;
				if(programchange && SynthSoundKeepsProgram(index,midiData[0] & 0x0F)) continue;
				if(!MIDImicrotonality && !PassOutEvent(status,index)) continue;
				if(direction == INmidi && !PassInEvent(status,index)) continue;
				}
			int port = MIDIoutputport[index];
			if(Out_port[index] < 0) continue;
			if(TraceMIDIinteraction || trace_all_interactions) {
				if(strlen(Message) > 0) {
					snprintf(line,sizeof(line),"%s, output %d:%d",Message,client,port);
					BPPrintMessage(0,odInfo,"%s\n",line);
					}
				else {
					if(trace_all_interactions) BPPrintMessage(0,odInfo,"Some message sent to output %d:%d\n",client,port);
					}
				}
			snd_seq_ev_set_source(&ev,Out_port[index]); // 2026-12-03: BP3's port connected to this output only (formerly the port number of the device)
			bytes_queued = snd_seq_event_output(Seq_handle,&ev);
			if(bytes_queued < 0) {
				if(trace_all_interactions) BPPrintMessage(0,odError,"=> Error sending MIDI event: %s\n", snd_strerror(bytes_queued));
				}
			else {
				if(trace_all_interactions) BPPrintMessage(0,odInfo,"Event queued successfully, %d bytes queued, index = %d\n", bytes_queued,index);
				}
			snd_seq_drain_output(Seq_handle);
			}
		snd_seq_free_event(&ev);
		return;   
    #endif
	}

// GET CLOCK TIME

UInt64 getClockTime(void) {  // Microseconds
	// 2026-11-14: UInt64 instead of unsigned long, which has only 32 bits on Windows: the clock wrapped around every 71.6 minutes,
	// and a time limit computed near the wrap (e.g. MaxConsoleTime) appeared to be exceeded at once
	UInt64 the_time;
    #if defined(_WIN64)
		LARGE_INTEGER freq, count;
		QueryPerformanceFrequency(&freq); // Get the frequency of the high-resolution performance counter
		QueryPerformanceCounter(&count);  // Get the current value of the performance counter
		// Seconds and remainder are converted separately: count * 1000000 would overflow after about 10 days of uptime
		the_time = (UInt64)(count.QuadPart / freq.QuadPart) * 1000000
			+ (UInt64)((count.QuadPart % freq.QuadPart) * 1000000 / freq.QuadPart);
    #elif defined(__APPLE__)
		the_time = (UInt64) clock_gettime_nsec_np(CLOCK_UPTIME_RAW_APPROX) / 1000;
    #elif defined(__linux__)
		struct timespec ts;
		clock_gettime(CLOCK_MONOTONIC, &ts); // CLOCK_MONOTONIC provides uptime, not affected by system time changes
		the_time = (UInt64)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
    #endif
	return(the_time);
	}
