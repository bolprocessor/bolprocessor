// ConsoleMain.c (BP3)
// August 7, 2013

/*  This file is a part of Bol Processor
This project was initiated by Bernard Bel in 1981 and further implemented
with the help of Jim Kippen, Srikumar K. Subramanian and Anthony Kozar.
Copyright (c) 1981-2026 by Bernard Bel and contributors
Copyright (c) 2013, 2019, 2020 by Anthony Kozar

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met: 

Redistributions of source code must retain the above copyright notice, 
this list of conditions and the following disclaimer. 

Redistributions in binary form must }roduce the above copyright notice,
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

/* #include <stdio.h>
#include <stdlib.h>
#include <string.h> */

#include "-BP3.h"
#include "-BP3main.h"
#ifdef _WIN32
#include <direct.h> // _mkdir() for option --images
#endif
// Comments "// note N (real-time Csound)" in this file refer to the numbered notes of the technical description of real-time Csound: https://bolprocessor.org/tech-analysis-of-real-time-csound/

// #include "ConsoleGlobals.h"
// #include "ConsoleMessages.h"

const size_t	READ_ENTIRE_FILE = 0;
char StopfileName[500] = {0};
char PanicfileName[500] = {0};
char PausefileName[500] = {0};
char ContinuefileName[500] = {0};
char TimefileName[500] = {0};
char SpacefileName[500] = {0}; // Created by produce.php when the space bar is pressed, see CheckSpaceBar()
char WaitSpacefileName[500] = {0}; // Created by the console while it waits for the space bar, so that produce.php can say so
char WaitfileName[500] = {0}; // Created by the console while it waits for a note, MIDI Start, Continue or Stop, or forever, see ShowWait()
extern char InteractionfileName[500]; // 2026-12-17 Defined in Interaction.c, see InteractionProblem()
char ReceivedfileName[500] = {0}; // Messages received from the MIDI input and performed, see ShowInteractionReceived() (2026-12-04)
char InstrumentfileName[500] = {0}; // 2026-12-22 Instruments played in real-time Csound, SuperCollider and OSC, see ShowInstrumentsSelected() (CsoundRealTime.c)
static int WaitShown = FALSE;
int KeepTimeFile = FALSE; // Set when the performance is stopped, so that produce.php can display its date

// function prototypes
void ConsoleInit(BPConsoleOpts* opts);
void PrintVersion(void);
void PrintShortVersion(void);
void PrintInputFilenames(BPConsoleOpts* opts);
void PrintUsage(char* programName);
int ParsePreInitArgs(int argc, char* args[], BPConsoleOpts* opts);
int ParsePostInitArgs(int argc, char* args[], BPConsoleOpts* opts);
int ApplyArgs(BPConsoleOpts* opts);
const char* ActionTypeToStr(action_t action);
int LoadInputFiles(const char* pathnames[WMAX]);
int LoadFileToTextHandle(int,char* pathname,TEHandle th);
int PrepareProdItemsDestination(BPConsoleOpts* opts);
int PrepareTraceDestination(BPConsoleOpts* opts);
int PrepareWeightsDestination(BPConsoleOpts* opts);
void CloseOutputDestination(int dest, BPConsoleOpts* opts, outfileidx_t fileidx);
int isInteger(const char* s);
void extract_and_append(char*,char*);

// globals only for the console app
int LoadedAlphabet = FALSE;
int LoadedData = FALSE;

char OutputDir[MAXLIN];
FILE * imagePtr;
FILE * outPtr;
FILE * weightPtr;
char imageFileName[500];
int N_image;
char ImagesFolder[MAXLIN] = ""; // 2026-12-03 Folder of the images given by option --images (otherwise the folder of the trace file)
int ImagesPianoroll = FALSE; // 2026-12-03 Option --pianoroll: pianoroll instead of object graph with --images and no settings file
long MaxConsoleTime; // seconds: time allowed for console work
int NumberScales, MaxScales, DefaultScaleParam, ToldAboutScale; // Microtonal scales loaded from tonality file
t_scale** Scale;
char LastSeen_scale[100]; // Last scale found during compilation of grammar
char Exported_scale[100],Exported_instrument[MAXINSTRUMENTS];
Handle mem_ptr[5000];
int i_ptr, hist_mem_ptr[5000], size_mem_ptr[5000];

int check_memory_use = FALSE;

int trace_scale = 0;
int trace_capture = 0;
int force_messages = 0;

int WarnedBlockKey,WarnedRangeKey;

int PrototypesLoaded = FALSE;
int WeightsFileExists = FALSE;

#ifndef __BP3_WASM__
int main (int argc, char* args[]) {
	int  result,i,j,this_size;
	long forgotten_mem, memory_before;
	time_t current_time;

	TraceAll = FALSE;
	MaxHandles = ZERO;
	MemoryUsed = 0;
	MemoryUsedInit = MemoryUsed;
	SkipFlag = FALSE;
	Interactive = FALSE;
	StopPlay = FALSE;
	PausePlay = FALSE;
	TraceMIDIinteraction = FALSE;
	MIDIcapture = FALSE;
	TimeStopped = Oldtimestopped = 0L;
	MIDIsyncDelay = 0; // ms default value. 2026-12-30 It was 380, which compensated an error of MaybeWait() - by Claude
	DisplayItems = FALSE;
	OutputDir[0] = '\0';

	NoteOffInputFilter = NoteOnInputFilter = KeyPressureInputFilter = ControlTypeInputFilter = ProgramTypeInputFilter = ChannelPressureInputFilter = PitchBendInputFilter = SysExInputFilter = TimeCodeInputFilter = SongPosInputFilter = SongSelInputFilter = TuneTypeInputFilter = EndSysExInputFilter = ClockTypeInputFilter = StartTypeInputFilter = ContTypeInputFilter = ActiveSenseInputFilter = ResetInputFilter = 3;
	
	LiveGrammar = LiveSettings = TraceLive = ChangedGrammar = NewGrammarWaiting = ChangedSettings = SyncChange = FALSE;
	LearnFromWeights = TRUE;
	strcpy(LiveFolder,"");
	strcpy(UrlToPush,"");
	ConsoleInit(&gOptions);
	ConsoleMessagesInit();
	result = ParsePreInitArgs(argc, args, &gOptions);
	if(result != OK) goto CLEANUP;
	
	if(gOptions.useStdErr)	{
		// split message output from "algorithmic output"
		SetOutputDestinations(odInfo|odWarning|odError|odUserInt, stderr);
		BPPrintMessage(0,odInfo,"Splitting message output from algorithmic output\n");
		}

	if(Inits() != OK) goto CLEANUP;
	
	result = ParsePostInitArgs(argc, args,&gOptions);
	if(result != OK) {
		// 2026-11-29 The interface waits for the 'done' file, e.g. after a failure to open real-time MIDI
		CreateDoneFile();
		return EXIT_SUCCESS;
		}
	result = LoadInputFiles(gOptions.inputFilenames);
	if(result != OK) goto CLEANUP;
	// some command-line options are applied after loading the settings file
	result = ApplyArgs(&gOptions);
	if(result != OK) goto CLEANUP;
	result = ApplyInteraction(); // 2026-12-04 After the settings and the note convention of the command line, applied again after each compilation (CompileCheck())
	if(result != OK) goto CLEANUP;
	
	TraceMemory = FALSE;

	MaxMIDIMessages = 1000L;  // May be increased if necesssary to deal with very large chunks of events in real time

	eventStack = (MIDI_Event*) malloc(MaxMIDIMessages * sizeof(MIDI_Event));
	if(eventStack == NULL) {
		// Memory allocation failed, handle it appropriately
		BPPrintMessage(0,odError,"=> Failed to allocate %ld cells for MIDI messages. Reduce ‘MaxMIDIMessages’ in ‘ConsoleMain.c’\n",MaxMIDIMessages);
		Panic = TRUE;
		goto CLEANUP;
		}
	if(rtMIDI && !MIDIcapture) BPPrintMessage(0,odInfo,"👉 Real-time events use a buffer of MaxMIDIMessages = %ld\n",(long)MaxMIDIMessages);
	
	eventCount = 0L;
	eventCountMax = MaxMIDIMessages - 50L;
	initTime = FirstEventTime = 0L; // microseconds
	ExpectedEndTime = ChunkEndTime = 0L;
	FirstGrammar = TRUE;
	InitOn = FALSE;
	Analyzing = FALSE;
	time(&SessionStartTime);
	ProductionTime = ProductionStartTime = PhaseDiagramTime = TimeSettingTime = (time_t) 0L;
	time(&ProductionStartTime);
	if(!MIDIcapture) {
		BPPrintMessage(0,odInfo,"\nBP3 Console completed its initialization and will use:");
		BPPrintMessage(0,odInfo,"\n%s\n%s\n\n",gOptions.inputFilenames[wGrammar],gOptions.inputFilenames[wData]);
		}
	
	CreateStopFile();
	SessionTime = clock();
	if(Seed == 0 && !gOptions.seedProvided) ReseedOrShuffle(NEWSEED);

	CopyStringToTextHandle(TEH[wStartString],"S\n");

	result = PrepareProdItemsDestination(&gOptions);
	if(result == OK)
		result = PrepareTraceDestination(&gOptions);

	if(ImagesFolder[0] != '\0') {
		// 2026-12-03 Option --images: without a settings file, graphics are created (object graph by default)
		if(gOptions.inputFilenames[iSettings] == NULL) {
			if(ImagesPianoroll) {
				ShowPianoRoll = TRUE; ShowObjectGraph = FALSE;
				}
			else if(!ShowPianoRoll) ShowObjectGraph = TRUE;
			ShowGraphic = TRUE;
			}
		else if(ImagesPianoroll)
			BPPrintMessage(0,odWarning,"👉 Option --pianoroll is ignored because the settings file chooses the graphics\n");
		if(ShowGraphic) BPPrintMessage(0,odInfo,"Images will be created in folder: %s\n",ImagesFolder);
		else BPPrintMessage(0,odWarning,"👉 No image will be created in %s because the settings file doesn't ask for graphics\n",ImagesFolder);
		}
	else {
		if(ImagesPianoroll)
			BPPrintMessage(0,odWarning,"👉 Option --pianoroll is ignored without option --images\n");
		if(NoTracePath)
			ShowObjectGraph = ShowPianoRoll = ShowGraphic = FALSE;
		}
	if(result == OK) {
		if(EventListOn) MakeEventListFile(&(gOptions.outputFiles[ofiEventListfile]));
		switch (gOptions.action) {
			case compile:
				result = CompileCheck();
				if(result != OK)  BPPrintMessage(0,odError,"=> CompileCheck() returned errors\n");
				break;
			case produce:
				if(LoadedData) {
					TEH[wStartString] = TEH[wData];
				//	result = ProduceItems(wData,FALSE,FALSE,NULL);
					BPPrintMessage(1,odInfo,"Using the specified start string\n");
					}
				result = ProduceItems(wStartString,FALSE,FALSE,NULL);
				break;
			case produce_items:
				break;
			case produce_all:
				AllItems = TRUE;
				time(&ProductionStartTime);
				result = ProduceItems(wStartString,FALSE,FALSE,NULL);
				break;
			case play:
				BPPrintMessage(0,odInfo,"Playing a single item...\n");
				PlaySelectionOn = TRUE;
				Improvize = FALSE;
				TextOffset start = 0;
				TextOffset end = GetTextLength(wData);
				SetSelect(start,end,TEH[wData]);
				result = PlaySelection(wData,0);
				if(result == OK) BPPrintMessage(0,odInfo,"\nErrors: 0\n");
				else if(Beta && result != OK && result != ABORT) BPPrintMessage(0,odError,"=> PlaySelection() returned errors\n");
				break;
			case play_item:
				BPPrintMessage(0,odInfo,"Playing...\n");
				break;
			case play_all:
				BPPrintMessage(0,odInfo,"Playing item(s) or chunks…\n");
				PlaySelectionOn = PlayChunks = TRUE;
				Improvize = FALSE;
				result = PlaySelection(wData,1);
				PlayAllChunks = FALSE;
				if(result == OK) BPPrintMessage(0,odInfo,"\nErrors: 0\n");
				else if(Beta && result != OK && result != ABORT) BPPrintMessage(0,odError,"=> PlaySelection() returned errors\n");
				break;
			case create_set:
				BPPrintMessage(0,odInfo,"\n👉 Creating AI training set ➡ metronome = 60 beats/mn, no graphics…\n");
				Create_set = TRUE;
				Improvize = FALSE;
				MIDIfileOn = TRUE;
				ResetControllers = ResetNotes = FALSE;
				EndFadeOut = 0.;
				ShowGraphic = ShowPianoRoll = ShowObjectGraph = FALSE;
				Pclock = Qclock = 1; // Speed will be set by the _tempo() instruction at the beginning
				PlaySelectionOn = PlayChunks = TRUE;
				result = PlaySelection(wData,1);
				PlayAllChunks = FALSE;
				result = OK;
			/*	if(result == OK) BPPrintMessage(0,odInfo,"\nErrors: 0\n");
				else if(result != OK && result != ABORT) BPPrintMessage(0,odError,"=> PlaySelection() returned errors, result = %d\n",result); */
				break;
			case analyze:
				BPPrintMessage(0,odInfo,"Analysing…\n");
				Analyzing = TRUE;
				if(CompileCheck() == OK && ShowNotBP(&Gram) == OK)	{
					PrepareWeightsDestination(&gOptions);
					int learn = WeightsFileExists;
					if(strcmp(ParseMode,"ANAL") == 0) learn = FALSE;
					if(learn) 
						BPPrintMessage(1,odInfo,"👉 Learning weights from examples\n");
					else
						BPPrintMessage(1,odInfo,"👉 Analysing all data\n");
					start = 0;
					end = GetTextLength(wData);
					SetSelect(start,end,TEH[wData]);
					result = AnalyzeSelection(learn);
					if(result != OK)  BPPrintMessage(0,odError,"=> AnalyzeSelection() returned errors\n");
					else if(learn) {
						NormaliseWeights();
						SaveWeightsToFile();
						fclose(weightPtr);
						}
					}
				break;
			case expand:
				BPPrintMessage(0,odInfo,"Expanding this item\n");
				Improvize = FALSE;
				result = ExpandSelection(wData);
				if(result == OK) BPPrintMessage(0,odInfo,"\nErrors: 0\n");
				else if(Beta && result != OK) BPPrintMessage(0,odError,"=> ExpandSelection() returned errors\n");
				break;
			case show_beats:
				break;
			case templates:
				result = ProduceItems(wStartString,FALSE,TRUE,NULL);
				result = OK;
				break;
			case enter_notes:
			 	curl_global_init(CURL_GLOBAL_DEFAULT);
				BPPrintMessage(0,odInfo,"\n👉 Entering MIDI notes to send them to the project file…\n");
				MIDIcapture = rtMIDI = TRUE;
				if(strlen(UrlToPush) < 1) {
					BPPrintMessage(0,odError,"=> No address to send the notes to: use option --note-url\n");
					result = ABORT;
					}
				else {
					while(TRUE) {
						if(WaitABit(400L) != OK) break; // 400 milliseconds
						}
					result = OK;
					}
				break;
			case no_action:
				  BPPrintMessage(0,odError, "=> Err. main(): action == no_action\n");
				break;
			default:
				  BPPrintMessage(0,odError, "=> Err. main(): action == %d\n", gOptions.action);
				break;
			}
		}
CLEANUP:
	// deallocate any remaining space obtained since Inits()
	MyDisposeHandle((Handle*)&Stream.code);
	Stream.imax = ZERO;
	Stream.period = ZERO;
	if(imagePtr != NULL) {
		BPPrintMessage(0,odInfo, "(Last image) ");
		result = EndImageFile();
		}
	// Close open files
	CloseMIDIFile();
	CloseEventListFile();
	// CloseFileAndUpdateVolume(&TraceRefnum);
	// CloseFileAndUpdateVolume(&TempRefnum);
	CloseCsScore(); // note 13 (real-time Csound)
	CsRTClose(); // note 16 (real-time Csound)
	PadGroupsEndOSC(); // 2026-12-20 Lights of the pads sent by OSC turned off
	OSCInputClose(); // 2026-12-19 OSC input (OSCInput.c)
	if(rtMIDI) {
		if(Panic) eventCount = 0L;
		while(eventCount > 0L) {
			if(MIDIflush(FALSE,FALSE) != OK) break;  // Process MIDI events
			if((result = WaitNextMIDIevent(10L)) != OK) break; // Sleep until the next event, at most 10 milliseconds
			}
		DMXClose(); // 2026-12-29 End of the lights, while the MIDI system is running
		WaitABit(100); // Sleep for 100 milliseconds
		if(!MIDIcapture) {
			BPPrintMessage(0,odInfo,"Duration = %.3f seconds\n",(double)LastTime/1000.); // Date of the last MIDI event
			if(ResetNotes) {
				AllNotesOffAllChannels(TRUE);
				}
			if(ResetControllers)  {
				AllControlsOffAllChannels(TRUE);
				}
			WaitABit(100); // 100 milliseconds
			}
		PadGroupsEnd(); // 2026-12-17 Lights of the pads turned off
		closeMIDISystem();
		WaitABit(100); // 100 milliseconds
		}
	DMXClose(); // 2026-12-29 Lights (DMX.c), if not done above
	CloseOutputDestination(odDisplay, &gOptions, ofiProdItems);
	CloseOutputDestination(odTrace, &gOptions, ofiTraceFile);
	if(WeightsFileExists) CloseOutputDestination(odWeights, &gOptions, ofiWeightsFile);
	Handle ptr = (Handle) p_Instance;
	MyDisposeHandle(&ptr);
	my_fclose(CapturePtr);
	CapturePtr = NULL;
	p_Instance = NULL;
	if(result == OK) {
		time(&current_time);
		if(ProductionTime > 0) BPPrintMessage(0,odInfo, "Production time: %ld seconds\n",(long)ProductionTime);
		if(PhaseDiagramTime > 0) BPPrintMessage(0,odInfo, "Phase-diagram filling time: %ld seconds\n",(long)PhaseDiagramTime);
		if(TimeSettingTime > 0) BPPrintMessage(0,odInfo, "Time-setting time: %ld seconds\n",(long)TimeSettingTime);
		if(!Analyzing && current_time > SessionStartTime && !Panic) BPPrintMessage(0,odInfo, "Total computation time: %ld seconds\n",(long)(current_time-SessionStartTime));
		}
//	else BPPrintMessage(0,odError, "=> result was: %d\n",result);
	if(strlen(TimefileName) > 0 && !KeepTimeFile) remove(TimefileName);
	if(strlen(WaitSpacefileName) > 0) remove(WaitSpacefileName);
	if(strlen(WaitfileName) > 0) remove(WaitfileName);
	if(strlen(ReceivedfileName) > 0) remove(ReceivedfileName);
	if(strlen(InstrumentfileName) > 0) remove(InstrumentfileName);
	CreateDoneFile();
	free(eventStack);
	return EXIT_SUCCESS;
	}
#endif // __BP3_WASM__

void CreateDoneFile(void) {
	FILE * thisfile;
	FILE * ptr;
	char line[MAXLIN];
	char* thefile;
	char* new_thefile;
	int length;
	
	if(gOptions.outputFiles[ofiTraceFile].name != NULL) {
	 //   BPPrintMessage(1,odInfo,"Creating 'done' file2: %s\n",gOptions.outputFiles[ofiTraceFile].name);
		my_sprintf(Message,"%s",gOptions.outputFiles[ofiTraceFile].name);
		trim_path(Message,line);
		thefile = str_replace(".txt","",line);
		if(thefile != NULL) {
			// Allocate new space for modified thefile to include "_done"
			new_thefile = malloc(strlen(thefile) + strlen("_done") + 1);
			if(new_thefile != NULL) {
				strcpy(new_thefile,thefile);
				strcat(new_thefile,"_done");
		  //      snprintf(StopfileName,sizeof(StopfileName),"%s",new_thefile);
				}
			else {
				BPPrintMessage(0,odError,"=> Memory allocation failed for new_thefile in CreateDoneFile()\n");
				return;
				}
			}
		else {
			BPPrintMessage(0,odError, "=> Memory allocation failed for thefile in CreateDoneFile()\n");
			return;
			}
	//	BPPrintMessage(0,odInfo,"\n_____________________\n");
		ptr = my_fopen(1,new_thefile,"w");
		if(ptr != NULL) {
			BPPrintMessage(0,odInfo,"Creating 'done' file: %s\n",new_thefile);
			fputs("bp completed work!\n",ptr);
			my_fclose(ptr);
			}
		else BPPrintMessage(0,odError,"=> Error creating 'done' file: %s\n",new_thefile);
		free(new_thefile);
		free(thefile);
		}
//	else BPPrintMessage(0,odError,"=> No path found in CreateDoneFile() [1]\n");
	return;
	}

void CreateStopFile(void) {
	char line[MAXLIN];
	char* thefile;
	char* new_thefile;
	my_sprintf(PausefileName,"%s","../temp_bolprocessor/messages/_pause");
	my_sprintf(ContinuefileName,"%s","../temp_bolprocessor/messages/_continue");
	// We may also need to read the "panic" file which is not specific to the project
	my_sprintf(PanicfileName,"%s","../temp_bolprocessor/messages/_panic");
	BPPrintMessage(0,odInfo,"Created path to expected '_panic' file: %s\n",PanicfileName);
	if(gOptions.outputFiles[ofiTraceFile].name != NULL) {
		my_sprintf(Message,"%s",gOptions.outputFiles[ofiTraceFile].name);
		trim_path(Message,line);
		thefile = str_replace(".txt","",line);
		if(thefile != NULL) {
			// Allocate new space for modified thefile to include "_stop"
			new_thefile = malloc(strlen(thefile) + strlen("_stop") + 1);
			if(new_thefile != NULL) {
				strcpy(new_thefile,thefile);
				strcat(new_thefile,"_stop");
				snprintf(StopfileName,sizeof(StopfileName),"%s",new_thefile);
				free(new_thefile);
				// The browser reads the "_time" file to display the date of the real-time MIDI performance
				snprintf(TimefileName,sizeof(TimefileName),"%s_time",thefile);
				remove(TimefileName);
				// _script(Wait for Space): see CheckSpaceBar()
				snprintf(SpacefileName,sizeof(SpacefileName),"%s_space",thefile);
				snprintf(WaitSpacefileName,sizeof(WaitSpacefileName),"%s_waitspace",thefile);
				remove(SpacefileName);
				remove(WaitSpacefileName);
				// Waits for a note, MIDI Start, Continue or Stop, or forever: see ShowWait()
				snprintf(WaitfileName,sizeof(WaitfileName),"%s_wait",thefile);
				remove(WaitfileName);
				snprintf(ReceivedfileName,sizeof(ReceivedfileName),"%s_received",thefile);
				remove(ReceivedfileName);
				snprintf(InstrumentfileName,sizeof(InstrumentfileName),"%s_instrument",thefile);
				remove(InstrumentfileName);
				// 2026-12-17 Problems of the interaction file, shown by the window of the performance (see InteractionProblem() in Interaction.c)
				snprintf(InteractionfileName,sizeof(InteractionfileName),"%s_interaction",thefile);
				remove(InteractionfileName);
				InteractionProblemsFlush();
				}
			else BPPrintMessage(0,odError, "=> Memory allocation failed for new_thefile in CreateStopFile()\n");
			free(thefile);
			BPPrintMessage(0,odInfo,"Created path to expected '_stop' file: %s\n",StopfileName);
			remove(StopfileName); // This is necessary because a stop file might still be in the temp_bolprocessor folder.
			}
		else {
			BPPrintMessage(0,odInfo,"=> Memory allocation failed for thefile in CreateStopFile()\n");
			return;
			}
		}
	else 
		BPPrintMessage(0,odInfo,"=> Cannot create path to the expected '_stop' file because no Trace path has been provided\n");
	return;
	}

FILE* CreateCaptureFile(FILE* oldptr) {
	FILE * thisfile;
	FILE * ptr;
	char line[MAXLIN];
	char* thefile;
	char* new_thefile;
	int length;
	if(oldptr != NULL) return oldptr;
	if(gOptions.outputFiles[ofiTraceFile].name != NULL) {
		my_sprintf(Message,"%s",gOptions.outputFiles[ofiTraceFile].name);
		trim_path(Message,line);
		thefile = str_replace(".txt","",line);
		if(thefile != NULL) {
			// Allocate new space for modified thefile to include "_capture"
			new_thefile = malloc(strlen(thefile) + strlen("_capture") + 1);
			if(new_thefile != NULL) {
				strcpy(new_thefile,thefile);
				strcat(new_thefile,"_capture");
				}
			else {
				BPPrintMessage(0,odError,"=> Memory allocation failed for new_thefile in CreateCaptureFile()\n");
				return NULL;
				}
			}
		else {
			BPPrintMessage(0,odError, "=> Memory allocation failed for thefile in CreateCaptureFile()\n");
			return NULL;
			}
		ptr = my_fopen(1,new_thefile,"w");
		free(thefile);
		if(ptr != NULL) {
			BPPrintMessage(0,odInfo,"Creating 'capture' file: %s\n",new_thefile);
			fprintf(ptr, "time\tnote\tevent\tsize\tsource\tpart\tstatus\tdata1\tdata2\tchannel\tcents correction\tmethod\n");
			free(new_thefile);
			return ptr;
			}
		}
//	else BPPrintMessage(0,odError,"=> No path found in CreateCaptureFile() [2]\n");
	return NULL;
	}

void WriteTimeFile(int force) {
	// Write the current date of the real-time MIDI performance (milliseconds) to the "_time" file
	// The page of produce.php polls this file (via time_poll.php) to display a clock
	// With 'force', write it now: this is the date at which the performance was stopped
	// The second number is the expected date of the end (ExpectedEndTime), 0 or -1 if unknown
	static UInt64 next_write = 0L;
	UInt64 now, elapsed;
	long date;
	FILE* ptr;
	long end;
	// With real-time Csound, MIDI ports (rtMIDI) only serve interaction: no NoteOn clears FirstNoteOn (fixed 2026-11-18)
	if((!rtMIDI && !CsoundRT) || (rtMIDI && !CsoundRT && FirstNoteOn) || StopPlay || PausePlay || strlen(TimefileName) == 0) return;
	now = getClockTime(); // microseconds
	if(!force && now < next_write) return;
	next_write = now + 200000L; // Every 200 ms
	// note 14 (real-time Csound)
	if(CsoundRT) date = CsRTDate(&end); // Real-time Csound, see CsoundRealTime.c
	else {
		elapsed = now - initTime;
		if(elapsed > TimeStopped) date = (long)((elapsed - TimeStopped) / 1000L) - MIDIsetUpTime; // milliseconds
		else date = 0L;
		end = ExpectedEndTime;
		}
	if(date < 0L) date = 0L;
	ptr = my_fopen(0,TimefileName,"w");
	if(ptr == NULL) return;
	fprintf(ptr,"%ld %ld\n",date,end);
	my_fclose(ptr);
	return;
	}

int stop(int now,char* where) {
	FILE * ptr;
	int r;
	if(Panic || EmergencyExit) return ABORT;
	DMXPoll(); // 2026-12-29 Clock of the lights (DMX.c)
	PadGroupsPoll(); // 2026-12-17 Lights of the pads pressed (PadGroups.c)
	if((r = OnKeyExecute()) != OK) return r; // 2026-12-04 Instructions of "IN On NOTE channel C do INSTRUCTION" for the keys received (Interaction.c)
	if(MIDIQuitRequested) {
		// 2026-12-04 Key of "IN Quit" in the interaction file ("-in"), received by HandleInputEvent(): same as the STOP button - fixed by Claude
		MIDIQuitRequested = FALSE;
		WriteTimeFile(TRUE);
		KeepTimeFile = TRUE;
		Improvize = PlayAllChunks = FALSE;
		BPPrintMessage(1,odInfo,"👉 Received the MIDI key that stops the performance (IN Quit, during « %s »)\n",where);
		Panic = EmergencyExit = TRUE;
		my_fclose(CapturePtr);
		CapturePtr = NULL;
		fflush(NULL);
		return ABORT;
		}
	if((r = ListenToEvents()) != OK) return r;
	if(OSCInputQuitTaken()) {
		// 2026-12-19 Message /bp/quit received by OSC input (OSCInput.c): same as the STOP button - Claude
		WriteTimeFile(TRUE);
		KeepTimeFile = TRUE;
		Improvize = PlayAllChunks = FALSE;
		BPPrintMessage(1,odInfo,"👉 Received the OSC message /bp/quit, which stops the performance (during « %s »)\n",where);
		Panic = EmergencyExit = TRUE;
		my_fclose(CapturePtr);
		CapturePtr = NULL;
		fflush(NULL);
		return ABORT;
		}
	WriteTimeFile(FALSE);
	UInt64 current_time = getClockTime(); // microseconds
	if(!now && (current_time < NextStop)) return(OK); // We only check _stop and _panic every 500 ms, in all modes: opening these files at each call slows down production considerably
	NextStop = current_time + 500000L; // microseconds
	if(strlen(StopfileName) == 0) return OK;
	ptr = my_fopen(0,StopfileName,"r");
	if(ptr) {
		WriteTimeFile(TRUE);
		KeepTimeFile = TRUE;
		Improvize = PlayAllChunks = FALSE;
		my_sprintf(Message,"Found 'stop' file (during « %s »): %s",where,StopfileName);
		Notify(Message,0);
		strcpy(Message,"");
		Panic = EmergencyExit = TRUE;
		my_fclose(ptr);
		my_fclose(CapturePtr);
		CapturePtr = NULL; // 2026-11-11: otherwise sendMIDIEvent() writes to the closed file and main() closes it again, which crashes on Linux - fixed by Claude
		fflush(NULL); // Save stdout and the trace before the MIDI cleanup
		return ABORT;
		}
	if(strlen(ContinuefileName) > 0) {
		ptr = my_fopen(0,ContinuefileName,"r");
		if(ptr) {
			my_fclose(ptr);
			PausePlay = FALSE;
			remove(PausefileName);
			remove(ContinuefileName);
			return OK;
			}
		}
	if(strlen(PausefileName) > 0) {
		ptr = my_fopen(0,PausefileName,"r");
		if(ptr) {
			my_fclose(ptr);
			PausePlay = TRUE;
		//	my_fclose(CapturePtr);
			return OK; // The pause file is not deleted immediately
			}
		}
	if(strlen(PanicfileName) > 0) {
		ptr = my_fopen(0,PanicfileName,"r");
		if(ptr) {
			WriteTimeFile(TRUE);
			KeepTimeFile = TRUE;
			Improvize = PlayAllChunks = FALSE;
			BPPrintMessage(0,odError,"👉 Found 'panic' file: %s\n",PanicfileName);
			my_fclose(ptr);
			DMXBlackout = TRUE; // 2026-12-29 Lights off at once
			Panic = EmergencyExit = TRUE;
			my_fclose(CapturePtr);
			CapturePtr = NULL; // 2026-11-11: see above
			fflush(NULL);
			return ABORT;
			}
		}
	return OK;
	}

void CreateImageFile(double time) {
	FILE* thisfile; 
	char* someline;
	char* thefile;
	char* new_thefile;
	char line1[MAXLIN], line2[MAXLIN], line3[MAXLIN];
	size_t length = 0;
	ssize_t number;
	char cwd[4096];
	
	if(!ShowGraphic) {
		return;
		}
	if(imagePtr != NULL) {
		int result = fflush(imagePtr);
		if(result != 0) {
			BPPrintMessage(0,odError, "=> Error #%d flushing image content\n,result");
			my_fclose(imagePtr);
			return;
			}
		result = EndImageFile();
		if(result != OK) return;
		}
	imageHits = 0;
	N_image++;
//	BPPrintMessage(0,odInfo,"N_image = %d\n",N_image);
	if(ImagesFolder[0] != '\0') // 2026-12-03 Option --images
		thefile = ImagesBaseName();
	else {
		if(gOptions.outputFiles[ofiTraceFile].name == NULL) {
			BPPrintMessage(0,odError,"=> Cannot create image file because no path is specified (options --traceout or --images)\n");
			N_image = 0;
			imagePtr = NULL; ShowGraphic = FALSE;
			return;
			}
		my_sprintf(line1,"%s",gOptions.outputFiles[ofiTraceFile].name);
		trim_path(line1,line2);
		thefile = str_replace(".txt","",line2);
		}
	if(thefile == NULL) {
		BPPrintMessage(0,odError, "=> Error CreateImageFile(). thefile == NULL\n,result");
		return;
		}
	if(time >= 0.)
		my_sprintf(line2,"_image_%03ld-%.2f_temp.html",(long)N_image,(double)time);
	else
		my_sprintf(line2,"_image_%03ld_temp.html",(long)N_image);
	new_thefile = malloc(strlen(thefile) + strlen(line2) + 1);
	strcpy(new_thefile,thefile);
	strcat(new_thefile,line2);
	free(thefile);
	BPPrintMessage(0,odInfo,"Creating image #%d: %s\n",N_image,new_thefile);
	if(strlen(new_thefile) >= sizeof(imageFileName)) {
		BPPrintMessage(0,odError,"=> The path of the image is too long: %s\n",new_thefile);
		free(new_thefile);
		N_image = 0;
		imagePtr = NULL; ShowGraphic = FALSE;
		return;
		}
	imagePtr = my_fopen(1,new_thefile,"w");
	strcpy(imageFileName,new_thefile);
	free(new_thefile);
	if(imagePtr == NULL) {
		BPPrintMessage(0,odError,"=> Could not create image file %s\n",imageFileName);
		N_image = 0;
		ShowGraphic = FALSE;
		return;
		}
	if(getcwd(cwd, sizeof cwd) == NULL) {
		BPPrintMessage(0,odError,"=> Could not read directory of image data: %s\n",strerror(errno));
		N_image = 0;
		imagePtr = NULL; ShowGraphic = FALSE;
		return;
		}
	convert_path(cwd);
	size_t len = strlen(cwd);
	if(len < 4 || strcmp(cwd + len - 4, "/php") != 0) strcat(cwd,"/php");
	if(strlen(cwd) > 259) {
		BPPrintMessage(0,odError,"=> Warning: this path might be too long: %s\n",cwd);
		imagePtr = NULL; ShowGraphic = FALSE;
		return;
		}
//  	BPPrintMessage(1,odInfo,"cwd = %s\n",cwd);
	my_sprintf(line1,"%s/CANVAS_header.txt",cwd);
//	BPPrintMessage(0,odInfo,"Reading %s\n",line1);
	thisfile = my_fopen(1,line1,"r");
	if(thisfile == NULL) {
		if(ImagesFolder[0] != '\0') // 2026-12-03 Silent for the interface, which always runs the console from php/
			BPPrintMessage(0,odError,"=> No image can be created: %s is missing. Run the console from the 'php' folder or from its parent folder\n",line1);
		my_fclose(imagePtr);
		remove(imageFileName);
		imagePtr = NULL; ShowGraphic = FALSE;
		return;
		}
	else {
		someline = (char*) malloc(MAXLIN);
		while(fgets(someline,sizeof(someline),thisfile) != NULL) {
			remove_carriage_returns(someline);
		//	BPPrintMessage(0,odInfo,"someline = %s\n",someline);
			fputs(someline,imagePtr);
			}
		my_fclose(thisfile);
		fputs("\n",imagePtr);
		free(someline);
		}
	return;
	}

int EndImageFile(void) {
	FILE* thisfile;
	char pick_a_line[400];
	char cwd[4096],line[400];
	char *final_name = NULL, *someline = NULL, *anotherline = NULL;
	size_t length;
	ssize_t number;
	int result;
	if(imagePtr == NULL) {
		BPPrintMessage(0,odError,"=> Error closing an image that is already closed\n");
		return ABORT;
		}
	if(imageHits < 1) {
		BPPrintMessage(0,odError, "Closing an empty image: %s\n",imageFileName);
		my_fclose(imagePtr);
		imagePtr = NULL; // 2026-11-15 Was left pointing to the closed file - fixed by Claude
		remove(imageFileName);
		return OK;
		}
	result = fflush(imagePtr);
	if(result != 0) {
		BPPrintMessage(0,odError, "=> Error #%d flushing image content\n,result");
		my_fclose(imagePtr);
		return ABORT;
		}
	imageHits = 0;
	if(getcwd(cwd,sizeof cwd) == NULL) {
		BPPrintMessage(0,odError,"=> Could not read directory of image data: %s\n",strerror(errno));
		N_image = 0;
		imagePtr = NULL; ShowGraphic = FALSE;
		return ABORT;
		}

	convert_path(cwd);
	size_t len = strlen(cwd);
	if(len < 4 || strcmp(cwd + len - 4, "/php") != 0) strcat(cwd,"/php");
	my_sprintf(line,"%s/CANVAS_footer.txt",cwd);
	thisfile = my_fopen(1,line,"r");
	if(thisfile == NULL) {
	 //   BPPrintMessage(0,odInfo,"%s is missing!\n",line);
		}
	else {
		while(fgets(pick_a_line,sizeof(pick_a_line),thisfile) != NULL) {
			remove_carriage_returns(pick_a_line);
			fputs(pick_a_line,imagePtr);
			}
		my_fclose(thisfile);
		}
	if(imagePtr != NULL) my_fclose(imagePtr);
	imagePtr = NULL;
	BPPrintMessage(0,odInfo,"Closing temporary image file\n");
	if(ShowGraphic) {
		// 2026-12-03 Only the suffix "_temp.html" is removed: the folder of option --images may contain "_temp" or spaces
		final_name = malloc(strlen(imageFileName) + 1);
		strcpy(final_name,imageFileName);
		char *suffix = strstr(final_name,"_temp.html");
		while(suffix != NULL && strstr(suffix + 1,"_temp.html") != NULL) suffix = strstr(suffix + 1,"_temp.html");
		if(suffix != NULL) strcpy(suffix,".html");
		if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"\n");
		BPPrintMessage(0,odInfo,"Finalizing image #%d: %s\n",N_image,final_name);
		imagePtr = my_fopen(1,final_name,"wb");
		thisfile = my_fopen(1,imageFileName,"rb");
		free(final_name);
		while(fgets(pick_a_line,sizeof(pick_a_line),thisfile) != NULL) {
	//		BPPrintMessage(0,odInfo,"pick_a_line: %s",pick_a_line);
			remove_carriage_returns(pick_a_line);
			if(strstr(pick_a_line,"THE_TITLE") != NULLSTR) {
				if(!PlaySelectionOn) someline = str_replace("THE_TITLE",gOptions.inputFilenames[wGrammar],pick_a_line);
				else someline = str_replace("THE_TITLE",gOptions.inputFilenames[wData],pick_a_line);
			//	BPPrintMessage(0,odInfo,"someline: %s",someline);
				fputs(someline,imagePtr);
				fflush(imagePtr);
				free(someline);
				}
			else if(strstr(pick_a_line,"THE_WIDTH") != NULLSTR) {
				my_sprintf(line,"%ld",WidthMax);
				someline = str_replace("THE_WIDTH",line,pick_a_line);
			//	BPPrintMessage(0,odInfo,"someline: %s",someline);
				fputs(someline,imagePtr);
				fflush(imagePtr);
				free(someline);
				}
			else if(strstr(pick_a_line,"THE_HEIGHT") != NULLSTR) {
				my_sprintf(line,"%ld",HeightMax);
				someline = str_replace("THE_HEIGHT",line,pick_a_line);
				fputs(someline,imagePtr);
				fflush(imagePtr);
				free(someline);
				}
			else {
				if(strlen(pick_a_line ) == 0) {
					BPPrintMessage(0,odError,"=> Err trying to write empty line to: %s\n",imageFileName);
					return ABORT;
					}
				if(imagePtr == NULL) {
					BPPrintMessage(0,odError,"=> Err trying to write to empty pointer in: %s\n",imageFileName);
					return ABORT;
					}
				fputs(pick_a_line,imagePtr);
				}
			}
		my_fclose(thisfile);
	/*	result = chmod(imageFileName,0777);
		if(result != 0) {
			BPPrintMessage(0,odError,"=> Err chmod() after closing %s\n",imageFileName);
			} */
		my_fclose(imagePtr);
	/*	result = chmod(final_name,0777);
		if(result != 0) {
			BPPrintMessage(0,odError,"=> Err chmod() after closing %s\n",final_name);
			} */
		}
	remove(imageFileName);
	imagePtr = NULL;
	BPPrintMessage(0,odInfo,"Removed %s\n",imageFileName);
	return OK;
	}


void ConsoleInit(BPConsoleOpts* opts) {	// OBSOLETE
	int i;
	opts->action = no_action;
	opts->itemNumber = 0;
	opts->startString = NULL;
	opts->midiInSource = NULL;
	opts->midiOutDestination = NULL;
	
	for (i = 0; i < WMAX; i++)	{
		opts->inputFilenames[i] = NULL;
		}
	for (i = 0; i < MAXOUTFILES; i++) {
		opts->outputFiles[i].name = NULL;
		opts->outputFiles[i].fout = NULL;
		opts->outputFiles[i].isOpen = FALSE;
		}

	opts->useStdErr = FALSE;
	opts->useStartString = FALSE;
	opts->seedProvided = FALSE;
	opts->outOptsChanged = FALSE;
	opts->displayItems = NOCHANGE;
	opts->writeCsoundScore = NOCHANGE;
	opts->writeMidiFile = NOCHANGE;
	opts->writeEventListFile = NOCHANGE;
	opts->useRealtimeMidi = NOCHANGE;
	opts->showProduction = NOCHANGE;
	opts->traceProduction = NOCHANGE;
	opts->noteConvention = NOCHANGE;
	opts->midiFileFormat = NOCHANGE;
	
	return;
	}

void PrintVersion(void) {
	BPPrintMessage(0,odInfo, "Bol Processor console app\n");
	BPPrintMessage(0,odInfo, "%s\n", IDSTRING);
	return;
	}

void PrintShortVersion(void) {
	BPPrintMessage(0,odInfo, "%s\n", SHORT_VERSION);
	return;
	}

const char gOptionList[] = 
	"OPTIONS (General):\n"
	"  -h or --help     print this help information\n"
	"  --version        print the program name, version #, and date compiled\n"
	"  --short-version  print just the version number\n"
	"\n"
	"ACTIONS:  Specify which operation to perform.  They are case-insensitive.\n"
	"  produce:          produce item(s) from the grammar using 'S' as a startup string\n"
	"  produce [-da fname]:          produce item(s) from the grammar using data in file 'fname' as a startup string\n"
	"  produce-all:      produce all items from the grammar using 'S' as a startup string\n"
	"  produce-all [-da fname]:      produce all items from the grammar using data in file 'fname' as a startup string\n"
	"\n"
	"  play:            play all items in the input data file\n"
	"  play-item N:      play the Nth item in the input data file (not implemented)\n"
// "  play-all:         play all items in the input data file\n"
	"  analyze:   analyze item in the input data file using the grammar\n"
// "  analyze-item N:   analyze the Nth item's derivation using the grammar\n"
	"  expand:           expand item in the input data file to a complete polymetric expression\n"
// "  show-beats N:     display the Nth item using periods to show the beats\n"
	"\n"
	"  compile:          check the syntax of input files and }ort errors\n"
	"  templates:        produce templates from the grammar\n"
	"  enter_notes:        enter notes from a MIDI input device (each one sent to the address given by --note-url)\n"
	"\n"
	"FILE-TYPES: Input files are automatically recognized if they use BP's naming\n"
	"            conventions (either prefixes or extensions).\n"
	"\n"
	"  The following file types can currently be loaded and used. Paths and names are given in 'fname':\n"
	"\n"
	"  -da fname:        load data file 'fname'\n"
// "  -gl fname:        load glossary file 'fname'\n"
	"  -gr fname:        load grammar file 'fname'\n"
	"  -to fname:        load tonality file 'fname'\n"
	"  -al fname:        load alphabet file 'fname'\n"
	"  -se fname:        load settings file 'fname'\n"
	"  -so fname:        load sound-object prototypes file 'fname'\n"
	"  -cs fname:        load Csound instrument definitions file 'fname'\n"
	"  -sc fname:        load SuperCollider instrument definitions file 'fname' (format of '-cs' files; instrument NAME is played by SynthDef NAME)\n"
	"  -wg fname:        create/modify rule weights file 'fname'\n"
	"  -tb fname:        load time base file 'fname' (ticks superposed to each item, sent to MIDI files and the MIDI output)\n"
	"  --note-url url:   with enter_notes, address to which each note is sent as 'url?note=NAME'\n"
	"  --mute-ticks:     don't play the ticks of the time base (the graphics show the beats instead)\n"
	"\n"
	"  -in fname:        load interaction file 'fname' (tasks assigned to MIDI messages received in real time)\n"
	"\n"
	"  These file-type markers currently are recognized but ignored:\n"
	"      -kb  -md  -mi  -tr  +sc \n"
	"\n"
/*	"  -de fname        load decisions file 'fname'\n"
	"  -in fname        load interaction file 'fname'\n"
	"  -kb fname        load keyboard file 'fname'\n"
	"  -md fname        load MIDI driver settings file 'fname'\n"
	"  -tb fname        load time base file 'fname'\n"
	"  -wg fname        load weights file 'fname'\n"
	"  +sc fname        load script file 'fname'\n"
 */
	"OPTIONS (Output):\n"
	"  -D or -d or --display:        print produced items to terminal output\n"
	"  --no-display:     don't print produced items to standard output (default)\n"
	"  -o outfile:             write produced items to file 'outfile'\n"
	"  -e or --use-stderr:     print messages to standard error instead of standard output\n"
	"  --traceout tracefile:   write compilation & trace output to file 'tracefile'\n"
	"  --images folder:        create the images (graphics) in 'folder' (created if missing), named after the project,\n"
	"                          e.g. Mozart_image_001-0.00.html, instead of next to the trace file. Without a settings\n"
	"                          file (-se), this option turns graphics on (object graph); with one, the settings decide.\n"
	"                          The console must be run from the 'php' folder or its parent (CANVAS_header.txt).\n"
	"  --pianoroll:            with --images and no settings file, draw pianorolls instead of object graphs\n"
	"\n"
	"  --csoundout outfile:    write Csound score to file 'outfile'\n"
	"  --midiout outfile:      write Midi score to file 'outfile'\n"
	"  --eventlistout outfile:      write event list to file 'outfile'\n"
// "  --midiformat num:       use Midi file format 0, 1, or 2 (default is 1)\n"
	"  --rtmidi:   play real-time Midi\n"
	"  --list-midi:   list the MIDI outputs and inputs available, then quit (no action needed)\n"
	"  --csoundrt port:        play real-time Csound, sending the score to a Csound server listening to UDP port 'port'\n"
	"                          of this computer, e.g. started with: csound -odac --port=10789 --orc 0-default.orc\n"
	"                          (with --csoundout, the score is also written to a file)\n"
	"                          (with --rtmidi, the MIDI ports are used for interaction, e.g. _script(wait for C3 channel 1))\n"
	"  --csoundrt-delay ms:    delay of the silent MIDI notes sent with real-time Csound (default 46 ms)\n"
	"  --scrt port[@host]:     play real-time SuperCollider, sending notes as OSC messages to a SuperCollider server (scsynth)\n"
	"                          listening to UDP port 'port' (57110 when started by SuperCollider) of this computer or of 'host'\n"
	"                          Instrument n is played by SynthDef \"bp<n>\", with arguments sustain, freq (Hz), vol, vel, pan...\n"
	"                          (options --csoundout, --rtmidi and --csoundrt-delay work as with --csoundrt)\n"
	"  --osc port[@host]:      play real-time OSC, sending notes as OSC messages (/bp/note, /bp/off...) at their dates to a program\n"
	"                          such as Max or Pd listening to UDP port 'port' of this computer or of 'host' (see CsoundRealTime.c)\n"
	"  --osc-csound port:      with --osc: also send the score lines to a real-time Csound server listening to UDP port 'port'\n"
	"                          of this computer, whose orchestra makes sounds of the movements (e.g. robot_horse.orc)\n"
	"  --osc-csound-instr list: with --osc-csound: send only the lines of these instruments, e.g. 3,4,6,8 (those of the orchestra)\n"
	"  --osc-csound-advance ms: with --osc-csound: start the lines this time earlier (the output buffer of Csound, up to 140 ms)\n"
	"  --rt-dump outfile:      with --csoundrt, --scrt or --osc: write the messages to file 'outfile' as text, each with its date,\n"
	"                          instead of sending them, and don't wait for real time (no server is needed: used for tests)\n"
	"  -li infile:             lights (DMX512): description of the lamps and of their cues, which are the objects having the same names\n"
	"  -sy infile:             in real-time MIDI, sound loaded in the synthesizer before the performance (system exclusive messages)\n"
	"  --check-lights infile:  list the incorrect lines of this description, then quit (no action needed)\n"
	"  --dmx host[:port]:      in real time, send the levels of the lights described by '-li' to this address by Art-Net\n"
	"                          (default UDP port 6454)\n"
	"  --dmx sacn[:host[:port]]: the same by the protocol sACN (E1.31), to all receivers (multicast) or to this address (port 5568)\n"
	"  --dmx-delay ms:         delay of the lights, to match the latency of the sound (negative: lights earlier)\n"
	"  --cue-osc host:port:    in real time, send the OSC messages of the cues (lines 'osc ...' of the '-li' file) to this lighting desk\n"
	"                          or program. Its lines 'msc ...' (MIDI Show Control) are sent to the MIDI outputs, with '--rtmidi'\n"
	"  --cuesout outfile:      not in real time: write the list of the cues of the lights, with their dates in the MIDI file,\n"
	"                          Csound score or event list (text with tabulations)\n"
	"  --dmxout outfile:       not in real time: write the levels of the lights, as a show of 'ola_recorder' (Open Lighting Architecture)\n"
	"  --osc-in port[@address]: in real time, receive OSC messages /bp/note, /bp/cc, /bp/K, /bp/script... on UDP port 'port' of\n"
	"                          this computer (or of 'address', e.g. 0.0.0.0 for all networks): they act as a MIDI input (see OSCInput.c)\n"
	"\n"
	"OPTIONS (Computation):\n"
/*	"  -s or --start string   use 'string' as the start string (default is \"S\")\n"
	"  -S startfile           read the start string from file 'startfile'\n" */
	"  --seed num:             seeds the random number generator with the integer 'num'\n"
	"  --show-production      outputs the work string at each step of producing items\n"
	"  --trace-production     outputs the work string & selected rule at each step of production\n"
	"(These options take precedence over the values in the settings file.)\n"
	"\n"
	"OPTIONS (Musical):\n"
	"  --english:              specifies that the input files use English note conventions\n"
	"  --french:               specifies that the input files use Italian/Spanish/French note conventions\n"
	"  --indian:               specifies that the input files use Indian note conventions\n"
	"  --keys:                 specifies that the input files use Midi note numbers\n"
	"(These options take precedence over the values in the settings file.)\n"
	"\n"
	"EXAMPLES OF COMMAND LINE (Unix):\n"
	"./bp produce -se ./ctests/-se.Mozart -o ./temp_bolprocessor/out.txt -gr ./ctests/-gr.Mozart -to ./tonality_resources/-to.Mozart --rtmidi --traceout ./temp_bolprocessor/trace_my_session_my_project.txt --english --seed 4\n"
	"(This will play the 'Mozart' project in real-time MIDI. If the --traceout option is not specified, no image will be created. With a non-zero seed, the random production can be repeated identically.)\n\n"
	"./bp play -se ./ctests/Imported_MusicXML/-se.Ombres_errantes -da ./[your_path]/0.bpda -to ./tonality_resources/-to.tryTunings --eventlistout ./my_output/Ombres_errantes.csv --traceout ./temp_bolprocessor/trace_my_session_my_project.txt --english\n"
	"(This will produce 'Ombres_errantes.csv', 'rameau_en_sib.scl' and 'rameau_en_sib.kbm' in the 'my_output' folder. If the --traceout option is not specified, no image will be created.)\n\n"
	"./bp produce -se ./ctests/-se.koto3 -gr ./ctests/-gr.koto3 -al ./ctests/-al.abc1 -so ./ctests/-so.abc1 --eventlistout ./my_output/koto3.csv --traceout ./temp_bolprocessor/trace_my_session_my_project.txt\n"
	"(This will produce 'koto3.csv' and 'abc1.json' in the 'my_output' folder. If the --traceout option is not specified, no image will be created.)\n\n"
	"csound -odac -d -m0 --port=10789 --orc ./csound_resources/tryCsound.orc &\n"
	"./bp play -se ./ctests/-se.tryCsound -cs ./csound_resources/-cs.tryCsound -da ./[your_path]/0.bpda --csoundrt 10789 --csoundout ./my_output/tryCsound.sco --traceout ./temp_bolprocessor/trace_my_session_my_project.txt --english\n"
	"(The first line starts a Csound server listening to UDP port 10789 with the orchestra 'tryCsound.orc' named in '-cs.tryCsound'. The second line plays the item saved in '0.bpda' (e.g. an item of '-da.tryCsound') in real-time Csound on this server, and also writes its score to 'tryCsound.sco' in the 'my_output' folder; --csoundout is optional. The server keeps running after the performance and can be used again; stop it with 'kill %%1' or 'pkill csound'.)\n\n"
	"./bp produce -se ./ctests/-se.Vina3 -gr ./ctests/-gr.vina3 -to ./tonality_resources/-to.Vina -sc ./supercollider_resources/-sc.Vina --scrt 57110 --rt-dump ./my_output/vina3.txt --english --seed 1\n"
	"(This will write to 'vina3.txt' in the 'my_output' folder the OSC messages that real-time SuperCollider would send to a server, one per line preceded by its date in seconds, without a server and without waiting for real time. The same works with --osc and --csoundrt. It is used for comparing the outputs of two versions of the console, see 'run-ctests.sh'.)\n"
	;

void PrintUsage(char* programName) {
	PrintVersion();
	BPPrintMessage(0,odInfo, "\nUsage:  %s action [options] { [file-type] inputfile }+\n\n", programName);
	BPPrintMessage(0,odInfo, gOptionList);
	return;
	}

/*	ParsePreInitArgs()
	
	Parses "early" command-line arguments such as --help and --version that cause
	BP to exit without performing other actions and for which we do not want 
	Inits() to run.
	
	Returns EXIT if program should exit when no error occured, ABORT if an error
	occured, or OK if program should continue.
 */
int ParsePreInitArgs(int argc, char* args[], BPConsoleOpts* opts) {
	int argn = 1;
	
	if(argc == 1) {
		PrintUsage(args[0]);
		BPPrintMessage(0,odError,"=> Not enough arguments...\n\n");
		return ABORT;
		}
	else if(argc < 1) {
		// can this ever happen?
		BPPrintMessage(0,odError, "=> Error in ParsePreInitArgs(): argc is %d\n", argc);
		return ABORT;
		}
	
	while(argn < argc) {
		if(strcmp(args[argn], "-h") == 0 || strcmp(args[argn], "--help") == 0)	{
			PrintUsage(args[0]);
			return EXIT;
			}
		if(strcmp(args[argn], "--version") == 0)	{
			PrintVersion();
			return EXIT;
			}
		if(strcmp(args[argn], "--short-version") == 0)	{
			PrintShortVersion();
			return EXIT;
			}
		if(strcmp(args[argn], "--list-midi") == 0)	{ // 2026-12-19 Lists the MIDI outputs and inputs, used by the button "Show/hide MIDI ports" of the interface
			ListMIDIPorts();
			return EXIT;
			}
		if(strcmp(args[argn], "--check-lights") == 0)	{ // 2026-12-29 Lists the incorrect lines of a lights file, used by the page of '-li' files of the interface (lights.php) - by Claude
			if(argn + 1 < argc) DMXLoadFile(args[argn + 1]);
			else BPPrintMessage(0,odError,"=> Missing file name after --check-lights\n");
			return EXIT;
			}
		
		// need to parse these args before Init() so that init messages are redirected
		if(strcmp(args[argn], "-e") == 0 || strcmp(args[argn], "--use-stderr") == 0)	{
			opts->useStdErr = TRUE;
			}
		++argn;
		}
	
	return OK;
	}

/*	Parses all command-line arguments, saves global options,
	action and input/output details (but does not perform actions).
	
	Returns ABORT if an error occured or OK if program should continue.
 */
int ParsePostInitArgs(int argc, char* args[], BPConsoleOpts* opts) {
	int argn = 1, arglen, w, resultinit, r;
	int argDone;
	action_t action = no_action;
	char* thepath;
	char* new_thepath;
	const char* lightsfile = NULL;
	const char* synthfile = NULL; // 2026-12-31

	Seed = 0L;
	while(argn < argc) {
		// check if it is an input file
		argDone = FALSE;
		if(args[argn][0] == '-' || args[argn][0] == '+') {
			// check for matching file prefix
			arglen = strlen(args[argn]);
		//	BPPrintMessage(1,odInfo,"@@ arg = %s\n",args[argn]);
			// FIXME: Need to ignore any path components before the filename when matching prefix
			for (w = 0; w < WMAX; w++) {
				// This comparison assumes all prefixes are 3 chars long (not including the '.')
				if(strncmp(args[argn],FilePrefix[w],3) == 0) {
					if(arglen == 3) {
						// argument is just the file prefix (eg. "-gr"),
						// so look at the next argument for the file name
						if(++argn < argc)  {
							if(w == wWeights) {
								opts->outputFiles[ofiWeightsFile].name = args[argn];
					//			BPPrintMessage(1,odInfo,"@@@ weights, arg = %s\n",args[argn]);
								}
							else opts->inputFilenames[w] = args[argn];
					//		BPPrintMessage(1,odInfo,"@@ w = %d, arg = %s\n",w,args[argn]);
							argDone = TRUE;
							}
						else {
							BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
							return ABORT;
							}
						}
					else if(arglen > 4 && args[argn][3] == '.') {
						//  argument is a complete file name (with 1+ chars after '.'), so just save it
						opts->inputFilenames[w] = args[argn];
						argDone = TRUE;
						}
					// else, check for other options below
					break;
					}
				}
			}
		// check for matching file extension
		else if((w = FindMatchingFileNameExtension(args[argn])) != wUnknown) {
			opts->inputFilenames[w] = args[argn];
			argDone = TRUE;
			}
		if(!argDone) {
			// check if it is an option
			if(args[argn][0] == '-') {
				if(strcmp(args[argn], "-d") == 0 || strcmp(args[argn], "-D") == 0 || strcmp(args[argn], "--display") == 0)	{ // Modified 2024-06-29
					opts->displayItems = TRUE;
					opts->outOptsChanged = FALSE;
					}
		//		else if(strcmp(args[argn], "-d") == 0 || strcmp(args[argn], "--no-display") == 0)	{
				else if(strcmp(args[argn], "--no-display") == 0)	{
					opts->displayItems = FALSE;
					opts->outOptsChanged = FALSE;
					}
				else  if(strcmp(args[argn], "-o") == 0)	{
					// look at the next argument for the output file name
					if(++argn < argc)  {
						opts->displayItems = TRUE;
						opts->outputFiles[ofiProdItems].name = args[argn];
						opts->outOptsChanged = TRUE;
						OutBPdata = TRUE;
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "-e") == 0 || strcmp(args[argn], "--use-stderr") == 0)	{
					// need to parse these args a second time to avoid "unknown option" error
					}
				else if(strcmp(args[argn], "--traceout") == 0)	{
					// look at the next argument for the output file name
					if(++argn < argc)  {
						opts->outputFiles[ofiTraceFile].name = args[argn];
						strcpy(TraceOutFilePath,args[argn]);
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--pianoroll") == 0)	{
					ImagesPianoroll = TRUE; // 2026-12-03 With --images and no settings file
					}
				else if(strcmp(args[argn], "--images") == 0)	{
					// 2026-12-03 Folder of the images, which are also created without a trace file
					if(++argn < argc)  {
						if(strlen(args[argn]) == 0 || strlen(args[argn]) > 400) {
							BPPrintMessage(0,odError, "\n=> Invalid folder name after %s\n\n", args[argn-1]);
							return ABORT;
							}
						strcpy(ImagesFolder,args[argn]);
						size_t len = strlen(ImagesFolder);
						while(len > 1 && (ImagesFolder[len-1] == '/' || ImagesFolder[len-1] == '\\'))
							ImagesFolder[--len] = '\0';
						if(!path_exists(ImagesFolder)) {
#ifdef _WIN32
							int r = _mkdir(ImagesFolder);
#else
							int r = mkdir(ImagesFolder,0775);
#endif
							if(r != 0) {
								BPPrintMessage(0,odError, "\n=> Could not create the folder of images %s: %s\n\n",ImagesFolder,strerror(errno));
								return ABORT;
								}
							}
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing folder name after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--csoundout") == 0)	{
					// look at the next argument for the output file name
					if(++argn < argc)  {
						opts->writeCsoundScore = TRUE;
						opts->outputFiles[ofiCsScore].name = args[argn];
						opts->outOptsChanged = TRUE;
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--midiout") == 0)	{
					// look at the next argument for the output file name
					if(++argn < argc)  {
						opts->writeMidiFile = TRUE;
						opts->outputFiles[ofiMidiFile].name = args[argn];
						strcpy(PathToMidiFile,args[argn]);
						opts->outOptsChanged = TRUE;
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--eventlistout") == 0)	{
					// look at the next argument for the output file name
					if(++argn < argc)  {
						opts->writeEventListFile = TRUE;
						opts->outputFiles[ofiEventListfile].name = args[argn];
						strcpy(PathToMidiFile,args[argn]);
						opts->outOptsChanged = TRUE;
						EventListOn = TRUE;
						FindOutputDirectory();
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--rtmidi") == 0)	{
					opts->useRealtimeMidi = TRUE;
					opts->outOptsChanged = TRUE;
					}
				else if(strcmp(args[argn], "--csoundrt") == 0)	{
					// note 1 (real-time Csound)
					// Real-time Csound (2026-11-16), see CsoundRealTime.c
					if(++argn < argc && (CsoundRTport = atoi(args[argn])) > 0 && CsoundRTport < 65536) {
						CsoundRT = TRUE;
						opts->writeCsoundScore = TRUE;
						opts->outOptsChanged = TRUE;
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect UDP port after --csoundrt\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--scrt") == 0)	{
					// Real-time SuperCollider (2026-11-20): the score is built as for real-time Csound, and its notes are sent
					// as OSC messages to a SuperCollider server (scsynth), see CsoundRealTime.c
					char *at;
					if(++argn < argc && (CsoundRTport = atoi(args[argn])) > 0 && CsoundRTport < 65536) {
						at = strchr(args[argn],'@');
						if(at != NULL) {
							if(strlen(at + 1) == 0 || strlen(at + 1) >= 256) {
								BPPrintMessage(0,odError, "\n=> Missing or incorrect host after --scrt %d@\n\n",CsoundRTport);
								return ABORT;
								}
							strcpy(SuperColliderHost,at + 1);
							}
						CsoundRT = SuperColliderRT = TRUE;
						opts->writeCsoundScore = TRUE;
						opts->outOptsChanged = TRUE;
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect UDP port after --scrt\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--osc") == 0)	{
					// Real-time OSC (2026-11-21): the score is built as for real-time Csound, and its notes are sent as generic OSC messages
					// (/bp/note, /bp/off...) to a program such as Max or Pd, at their dates, see CsoundRealTime.c
					char *at;
					if(++argn < argc && (CsoundRTport = atoi(args[argn])) > 0 && CsoundRTport < 65536) {
						at = strchr(args[argn],'@');
						if(at != NULL) {
							if(strlen(at + 1) == 0 || strlen(at + 1) >= 256) {
								BPPrintMessage(0,odError, "\n=> Missing or incorrect host after --osc %d@\n\n",CsoundRTport);
								return ABORT;
								}
							strcpy(SuperColliderHost,at + 1);
							}
						CsoundRT = OSCRT = TRUE;
						opts->writeCsoundScore = TRUE;
						opts->outOptsChanged = TRUE;
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect UDP port after --osc\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--osc-csound") == 0)	{
					// 2026-11-29 With --osc: the score lines are also sent to a real-time Csound server listening to this UDP port of this computer,
					// so that an orchestra makes sounds of the movements of a robot (e.g. "robot_horse.orc"), see CsoundRealTime.c
					if(++argn < argc && (OSCCsoundPort = atoi(args[argn])) > 0 && OSCCsoundPort < 65536) {}
					else {
						OSCCsoundPort = 0;
						BPPrintMessage(0,odError, "\n=> Missing or incorrect UDP port after --osc-csound\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--osc-csound-instr") == 0)	{
					// 2026-11-29 Instruments whose lines are sent to Csound with --osc-csound, those of its orchestra, e.g. "3,4,6,8"
					if(++argn < argc && strspn(args[argn],"0123456789,") == strlen(args[argn])) OSCCsoundInstruments = args[argn];
					else {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect list of instruments after --osc-csound-instr (numbers separated by commas)\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--osc-csound-advance") == 0)	{
					// 2026-11-29 With --osc-csound: the lines are started this time (ms) earlier, the time of the output buffer of Csound,
					// so that the sound comes out with the OSC messages
					if(++argn < argc && isdigit((unsigned char) args[argn][0]) && atoi(args[argn]) <= 140) OSCCsoundAdvance = atoi(args[argn]);
					else {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect number of milliseconds (up to 140) after --osc-csound-advance\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--osc-in") == 0)	{
					// 2026-12-19 OSC input: messages /bp/... received on this UDP port act as a MIDI input (OSCInput.c) - Claude
					if(++argn >= argc || OSCInputOption(args[argn]) != OK) {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect UDP port after --osc-in (e.g. 7401, or 7401@0.0.0.0 for all networks)\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "-li") == 0)	{
					// 2026-12-29 File describing the lights and their cues, named by "-li.NAME" on top of a grammar or data (DMX.c) - Claude
					if(++argn < argc) lightsfile = args[argn];
					else {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "-sy") == 0)	{
					// 2026-12-31 Sound loaded in the synthesizer before the performance, named by "-sy.NAME" on top of a grammar or data (SynthSound.c) - Claude
					if(++argn < argc) synthfile = args[argn];
					else {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--dmx") == 0)	{
					// 2026-12-29 Address to which the levels of the lights are sent by Art-Net, in real time (DMX.c) - Claude
					if(++argn >= argc || DMXOption(args[argn]) != OK) {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect address after --dmx (e.g. 127.0.0.1, 192.168.1.50:6454, sacn, or sacn:192.168.1.50)\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--cue-osc") == 0)	{
					// 2026-12-29 Lighting desk receiving the OSC messages of the cues, in real time (DMX.c) - Claude
					if(++argn >= argc || DMXCueOSCOption(args[argn]) != OK) {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect address after --cue-osc (e.g. 192.168.1.60:8000)\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--cuesout") == 0 || strcmp(args[argn], "--dmxout") == 0)	{
					// 2026-12-29 List of the cues and levels of the lights written to files, when not in real time (DMX.c) - Claude
					if(++argn >= argc || DMXFileOption(strcmp(args[argn-1], "--dmxout") == 0,args[argn]) != OK) {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--dmx-delay") == 0)	{
					// 2026-12-29 Delay (ms) of the lights, matching the latency of the sound (DMX.c) - Claude
					if(++argn >= argc || DMXDelayOption(args[argn]) != OK) {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect number of milliseconds after --dmx-delay\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--rt-dump") == 0)	{
					// 2026-11-22 With --csoundrt, --scrt or --osc: the messages are written to a file as text instead of being sent,
					// without waiting for real time, so that the outputs of two builds can be compared (run-ctests.sh)
					if(++argn < argc) CsRTDumpName = args[argn];
					else {
						BPPrintMessage(0,odError, "\n=> Missing filename after %s\n\n", args[argn-1]);
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--csoundrt-delay") == 0)	{
					// note 22 (real-time Csound): delay (ms) of silent MIDI notes, the time of the output buffer of the Csound server
					if(++argn < argc && isdigit((unsigned char) args[argn][0]) && atoi(args[argn]) <= 10000) CsoundRTMidiDelay = atoi(args[argn]);
					else {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect number of milliseconds after --csoundrt-delay\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--english") == 0)	{
					opts->noteConvention = ENGLISH;
					}
				else if(strcmp(args[argn], "--french") == 0)	{
					opts->noteConvention = FRENCH;
					}
				else if(strcmp(args[argn], "--indian") == 0)	{
					opts->noteConvention = INDIAN;
					}
				else if(strcmp(args[argn], "--keys") == 0)	{
					opts->noteConvention = KEYS;
					}
				else if(strcmp(args[argn], "--midiformat") == 0)	{
					// look at the next argument for an integer
					if(++argn < argc && isInteger(args[argn]))  {
						opts->midiFileFormat = (int) atol(args[argn]);
						if(opts->midiFileFormat < 0 || opts->midiFileFormat > 2) {
							BPPrintMessage(0,odError, "\n=> midiformat must be 0, 1, or 2\n\n");
							return ABORT;
							}
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing number after --midiformat\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--seed") == 0)	{
					// look at the next argument for an integer seed
					if(++argn < argc && isInteger(args[argn]))  {
						Seed = opts->seed = (unsigned int) atol(args[argn]);
						opts->seedProvided = TRUE;
						}
					else {
						BPPrintMessage(0,odError, "\n=> Missing number after --seed\n\n");
						return ABORT;
						}
					}
				else if(strcmp(args[argn], "--show-production") == 0)	{
					opts->showProduction = TRUE;
					}
				else if(strcmp(args[argn], "--note-url") == 0)	{
					// 2026-12-30 Address to which "enter_notes" sends each note, given by the interface instead of being read in the settings file - Claude
					if(++argn >= argc || strlen(args[argn]) == 0 || strlen(args[argn]) >= sizeof(UrlToPush)) {
						BPPrintMessage(0,odError, "\n=> Missing or incorrect address after --note-url\n\n");
						return ABORT;
						}
					strcpy(UrlToPush,args[argn]);
					UrlToPushGiven = TRUE;
					}
				else if(strcmp(args[argn], "--mute-ticks") == 0)	{
					// 2026-11-25 The ticks of the time base (-tb file) are not played, but still shown in the graphics
					TimeBaseMute(TRUE);
					}
				else if(strcmp(args[argn], "--trace-production") == 0)	{
					opts->traceProduction = TRUE;
					}
				else {
					BPPrintMessage(0,odError, "\n=> Unknown option '%s'\n", args[argn]);
					BPPrintMessage(0,odError, "Use '%s --help' to see help information.\n\n", args[0]);
					return ABORT;
					}
				}
			else {
				// check if it is an action
				// FIXME? help says that actions are case-insensitive
				if(strcmp(args[argn], "compile") == 0)	{
					action = compile;
					}
				else if(strcmp(args[argn], "produce") == 0)	{
					action = produce;
					}
				else if(strcmp(args[argn], "produce-items") == 0)	{
					action = produce_items;
					// FIXME: look for the item number in next arg
					}
				else if(strcmp(args[argn], "produce-all") == 0)	{
					action = produce_all;
					}
				else if(strcmp(args[argn], "play") == 0)	{
					action = play;
					}
				else if(strcmp(args[argn], "play-item") == 0)	{
					action = play_item;
					// FIXME: look for the item number in next arg
					}
				else if(strcmp(args[argn], "play-all") == 0)	{
					action = play_all;
					}
				else if(strcmp(args[argn], "create_set") == 0)	{
					action = create_set;
					}
				else if(strcmp(args[argn], "analyze") == 0)	{
					action = analyze;
					}
				else if(strcmp(args[argn], "expand") == 0)	{
					action = expand;
					}
				else if(strcmp(args[argn], "show-beats") == 0)	{
					action = show_beats;
					// FIXME: look for the item number in next arg
					}
				else if(strcmp(args[argn], "templates") == 0)	{
					action = templates;
					}
				else if(strcmp(args[argn], "enter_notes") == 0) {
					action = enter_notes;
					}
				else {
					BPPrintMessage(0,odError, "\n=> Unknown action '%s'\n", args[argn]);
					BPPrintMessage(0,odError, "If '%s' is an input file, indicate the file type (eg. '-gr %s')\n",args[argn],args[argn]);
					BPPrintMessage(0,odError, "Use '%s --help' to see help information.\n\n", args[0]);
					return ABORT;
					}
				
				// More than one action is not allowed
				if(action != no_action && opts->action != no_action)	{
					BPPrintMessage(0,odError, "\n=> Only one action is allowed but two were given: '%s' & '%s'\n\n",ActionTypeToStr(opts->action), ActionTypeToStr(action));
					return ABORT;
					}
				
				opts->action = action;
				}
			}
		++argn;
		}
	
	if(opts->action == no_action)	{
		BPPrintMessage(0,odError, "\n=> Missing required action command in arguments.\n");
		BPPrintMessage(0,odError, "Use '%s --help' to see help information.\n\n", args[0]);
		return ABORT;
		}
	// note 1 (real-time Csound)
	// With --rtmidi as well, notes are played by Csound and the MIDI ports are used for interaction:
	// waiting for MIDI events, sending MIDI messages, input filters (see CsRTScripts() in CsoundRealTime.c)
	if(CsoundRT) {
		if(CsRTOpen() != OK) return ABORT;
		if(opts->useRealtimeMidi == TRUE && (opts->outputFiles[ofiTraceFile].name == NULL || strlen(opts->outputFiles[ofiTraceFile].name) == 0)) {
			BPPrintMessage(0,odWarning,"=> MIDI ports cannot be used without a trace path (--traceout). Real-time Csound will play without MIDI input and output\n");
			opts->useRealtimeMidi = FALSE;
			}
		}
	// 2026-12-29 Lights, in real time or with --rt-dump. The performance goes on without them if they can't be controlled (DMX.c) - Claude
	if(lightsfile != NULL && opts->action != compile) DMXLoadFile(lightsfile);
	DMXOpen(opts->useRealtimeMidi == TRUE || CsoundRT);
	// 2026-12-19 OSC input, opened before the MIDI system since it makes BP3 interactive (on Linux, ALSA is then read without blocking) - Claude
	if(OSCInputOpen((opts->useRealtimeMidi == TRUE || CsoundRT) && CsRTDumpName == NULL) != OK) return ABORT;
	if(opts->useRealtimeMidi == TRUE) {
	// BPPrintMessage(0,odInfo,"opts->outputFiles[ofiTraceFile].name = %s\n",opts->outputFiles[ofiTraceFile].name);
		if(opts->outputFiles[ofiTraceFile].name == NULL) {
			BPPrintMessage(0,odError, "=> The path to the trace file is missing\n");
			return ABORT;
			}
		if(strlen(opts->outputFiles[ofiTraceFile].name) == 0) {
			BPPrintMessage(0,odError, "=> The path to the trace file is missing\n");
			return ABORT;
			}
		thepath = str_replace(".txt","",opts->outputFiles[ofiTraceFile].name);
		if(thepath == NULL) {
			BPPrintMessage(0,odError, "=> Error ParsePostInitArgs(). thepath == NULL\n,result");
			return ABORT;
			}
		new_thepath = malloc(strlen(thepath) + strlen("_midiport") + 1);
		if(new_thepath == NULL) {
			BPPrintMessage(0,odError, "=> Error ParsePostInitArgs(). new_thepath == NULL\n,result");
			return ABORT;
			}
		strcpy(new_thepath,thepath);
		free(thepath);
		strcat(new_thepath,"_midiport");
		strcpy(Midiportfilename,new_thepath);
	 //   BPPrintMessage(0,odInfo,"Midiportfilename = %s\n",Midiportfilename);
		rtMIDI = TRUE;
		resultinit = initializeMIDISystem();
		if(new_thepath != NULL) free(new_thepath);
		if(resultinit != OK && CsoundRT) {
			// Real-time Csound does not need MIDI to play: it goes on without MIDI input and output
			BPPrintMessage(0,odWarning,"=> MIDI ports could not be opened. Real-time Csound will play without MIDI input and output\n");
			rtMIDI = Interactive = FALSE;
			opts->useRealtimeMidi = FALSE;
			return OK;
			}
		if(resultinit != OK) {
			Panic = TRUE;
			rtMIDI = FALSE;
			return ABORT;
			}
		if(rtMIDI) {
			if((r = MIDIflush(FALSE,FALSE)) != OK) return r;
			Notify("Real-time MIDI started",0);
			// 2026-12-31 Sound of the synthesizer. In real-time Csound, SuperCollider and OSC, the notes are not played by MIDI
			if(synthfile != NULL && !CsoundRT && SynthSoundLoad(synthfile) == OK) SynthSoundSend();
			}
		else if(CsoundRT) {
			// 2026-12-22 No MIDI port connected in real-time Csound, SuperCollider or OSC, which play without MIDI: Notify(...,1) opened a dialog (zenity on Linux, 5 s; MessageBox on Windows) that delayed the performance - fixed by Claude
			BPPrintMessage(0,odInfo,"👉 No MIDI input or output is connected: this performance will be played without MIDI\n");
			rtMIDI = Interactive = FALSE;
			opts->useRealtimeMidi = FALSE;
			}
		else Notify("Real-time MIDI failed to start",1);
		}
	return OK;
	}

/*	ApplyArgs()
	
	Applies command-line options to global options after the settings
	file (if any) is loaded.  This allows options in the settings file
	to be overridden on the command line.
	
	Returns ABORT if an error occured or OK if program should continue.
 */
int ApplyArgs(BPConsoleOpts* opts) {
	// If any of the score output or performance options were specified,
	// then ignore all of those options from the settings file!
	if(opts->outOptsChanged) {
		OutCsound = WriteMIDIfile = WriteEventListfile = rtMIDI = FALSE;
		}
	
	// apply options that were explicitly given on the command line
	if(opts->displayItems != NOCHANGE)		DisplayItems = opts->displayItems;
	if(opts->writeCsoundScore != NOCHANGE)	OutCsound = opts->writeCsoundScore;
	if(opts->writeMidiFile != NOCHANGE)	WriteMIDIfile = opts->writeMidiFile;
	if(opts->writeEventListFile != NOCHANGE)	WriteEventListfile = opts->writeEventListFile;
	if(opts->useRealtimeMidi != NOCHANGE)	rtMIDI = opts->useRealtimeMidi;
	if(opts->traceProduction != NOCHANGE)	{
		DisplayProduce = opts->traceProduction;
		TraceProduce = opts->traceProduction;
		}
	// showProduction could be enabled after traceProduction is disabled
	if(opts->showProduction != NOCHANGE)	DisplayProduce = opts->showProduction;
	if(opts->noteConvention != NOCHANGE)	NoteConvention = opts->noteConvention;
	if(opts->midiFileFormat != NOCHANGE)	MIDIfileType = opts->midiFileFormat;
	if(Seed > 0 && !MIDIcapture) {
		BPPrintMessage(0,odInfo, "Random seed = %u\n", Seed);
		ResetRandom();
		}
	if(opts->outputFiles[ofiProdItems].name == NULL && opts->outputFiles[ofiTraceFile].name != NULL
			&& (rtMIDI || CsoundRT) && !CsRTDumping() && !WriteEventListfile
			&& opts->outputFiles[ofiMidiFile].name == NULL && opts->outputFiles[ofiCsScore].name == NULL) { // OutCsound is also set by real-time Csound, SuperCollider and OSC
		// 2026-12-18 In real time with no output file (the interface: real-time MIDI, Csound, SuperCollider, OSC), the items produced
		// were written among the messages of the console ("Show process"), e.g. hundreds of lines {stand _ _ _, - - - -, - - - -} in an improvisation.
		// They are no longer written. Run from a terminal (no --traceout), the console still displays them.
		SetOutputDestinations(odDisplay,NULL);
		}
	return OK;
	}

const char* ActionTypeToStr(action_t action) {
	switch (action) {
		case no_action:		return "none";
		case compile:		return "compile";
		case produce:		return "produce";
		case produce_items:	return "produce-items";
		case produce_all:	return "produce-all";
		case play:			return "play";
		case play_item:		return "play-item";
		case play_all:		return "play-all";
		case analyze:		return "analyze";
		case expand:	return "expand";
		case show_beats:	return "show-beats";
		case templates:		return "templates";
		default:
			  BPPrintMessage(0,odError, "=> Err. ActionTypeToStr(): action == %d\n", action);
		}
	
	return "";
	}


void PrintInputFilenames(BPConsoleOpts* opts) {
	int w;
	for (w = 0; w < WMAX; w++) {
		if(opts->inputFilenames[w] != NULL)
			BPPrintMessage(0,odInfo, "opts->inputFilenames[%s] = %s\n", WindowName[w], opts->inputFilenames[w]);
		}
	return;
	}


void GetFileName(char* name,const char* path) { // Added by BB 4 Nov 2020
	char c;
	int i,j;
//	BPPrintMessage(0,odInfo, "\npath = %s\n",path);
	for(i = strlen(path) - 1; i >= 0; i--) {
		c = path[i];
		if(c == '/') {
			i++; break;
			}
		}
	for(i = i, j = 0; i < strlen(path); i++) {
		c = path[i];
		if(c == ' ') c = '_';
		name[j++] = c;
		}
	name[j] = '\0';
	return;
	}

/*	Calls LoadFileToTextHandle() for each file in pathnames and copies the contents
	to the corresponding TextHandle in TEH[].  pathnames must be an array of 
	WMAX file/path names with file types that match the window indices in -BP3.h.
	Returns MISSED if an error occured or OK if successful. */

int LoadInputFiles(const char* pathnames[WMAX]) {
	int w, result;
	for(w = 0; w < WMAX; w++) {
		// The order of reading these files is important. For instance, iObjects should occur after wCsoundResources
		if(pathnames[w] != NULL) {
		//	BPPrintMessage(0,odInfo,"pathnames[%d] = %s\n",w,pathnames[w]);
			switch(w) {
				case wGrammar:
				case wAlphabet:
				case wStartString:
				case wData:
				case wGlossary:
					BPPrintMessage(0,odInfo, "Reading %s file: %s\n", DocumentTypeName[w], pathnames[w]);
					result = LoadFileToTextHandle(w,(char*)pathnames[w],TEH[w]);
					if(result != OK)  {
						BPPrintMessage(0,odError,"=> This file cannot be loaded. Try saving the grammar or data first.\n");
						return result;
						}
					switch(w) {
						case wAlphabet:
							LoadedAlphabet = TRUE;
							break;
						case wData:
							LoadedData = TRUE;
							break;
						case wGlossary: // 2026-12-06 Compiled by UpdateGlossary() (see Glossary.c)
							strcpy(FileName[wGlossary],pathnames[w]);
							LoadedGl = TRUE; CompiledGl = FALSE;
							break;
						}
					break;
				case wCsoundResources:
					strcpy(FileName[wCsoundResources],pathnames[w]);
					result = LoadCsoundInstruments(0,1);
					if(result != OK)  return result;
					break;
				case wSuperColliderResources:
					// 2026-11-20 A "-sc" file has the format of a "-cs" file. Its instruments are played by the SynthDefs of the same names
					// in real-time SuperCollider (see SCRTNoteMessage()). It replaces a "-cs" file given as well.
					if(pathnames[wCsoundResources] != NULL) BPPrintMessage(0,odWarning,"=> Both a '-cs' and a '-sc' file are given: the instruments of the '-sc' file are used\n");
					if(LoadedCsoundInstruments) {
						// 2026-11-27 The Csound scores of sound-objects are written for the instruments of the '-cs' file loaded before (named by the '-so' file): keep the pitch format and argument of each instrument, so that their pitches are read correctly once the '-sc' file replaces these instruments (CscoreWrite()). Values such as "4.05" (OPPC) were read as frequencies in Hz - fixed by Claude
						int ins_cs,index_cs;
						for(ins_cs = 0; ins_cs < Jinstr; ins_cs++) {
							index_cs = (*p_CsInstrumentIndex)[ins_cs];
							if(index_cs < 0 || index_cs >= MAXINSTRUMENTS) continue;
							ObjectCsPitchFormat[index_cs] = (*p_CsPitchFormat)[ins_cs];
							ObjectCsPitchIndex[index_cs] = (*p_CsPitchIndex)[ins_cs];
							}
						}
					else {
						// 2026-11-27 No '-cs' file: the Csound scores of sound-objects are read as by the default instrument (ResetCsoundInstrument()), pitch in OPPC format at argument 4 (-da.tryMiscObjects, -so.tryObjects) - fixed by Claude
						int index_cs;
						for(index_cs = 0; index_cs < MAXINSTRUMENTS; index_cs++) {
							ObjectCsPitchFormat[index_cs] = OPPC;
							ObjectCsPitchIndex[index_cs] = 4;
							}
						}
					strcpy(FileName[wCsoundResources],pathnames[w]);
					LoadedCsoundInstruments = FALSE;
					result = LoadCsoundInstruments(0,1);
					if(result != OK)  return result;
					SuperColliderResource = TRUE;
					break;
				case wTonality:
					strcpy(FileName[wTonality],pathnames[w]);
					result = LoadTonality();
					if(result != OK)  return result;
					break;
				case iSettings:
					BPPrintMessage(0,odInfo, "Reading settings file: %s\n", pathnames[w]);
					result = LoadSettings(pathnames[w],FALSE);
					if(result != OK)  return result;
					break;
				case iObjects:
					BPPrintMessage(0,odInfo, "Reading sound-object prototypes file: %s\n", pathnames[w]);
					strcpy(FileName[iObjects],pathnames[w]);
					result = LoadObjectPrototypes(0,1);
					if(result != OK)  return result;
					break;
				case wInteraction: // 2026-12-04 Interaction file, applied by ApplyInteraction() (see Interaction.c)
					BPPrintMessage(0,odInfo, "Reading interaction file: %s\n", pathnames[w]);
					result = LoadFileToTextHandle(w,(char*)pathnames[w],TEH[w]);
					if(result != OK)  {
						BPPrintMessage(0,odError,"=> The interaction file cannot be loaded: %s\n",pathnames[w]);
						return result;
						}
					strcpy(FileName[wInteraction],pathnames[w]);
					LoadedIn = TRUE;
					break;
				case wTimeBase: // 2026-11-25 Ticks superposed to the performance (see TimeBase.c)
					result = LoadTimeBase(pathnames[w]);
					if(result != OK)  return result;
					break;
				case iWeights: // Only output
					break;
				default:
					BPPrintMessage(0,odWarning, "Ignoring %.3s %s (%s files are currently unsupported)\n", FilePrefix[w], pathnames[w], DocumentTypeName[w]);
					break;
				}
			}
		}
	return OK;
	}

/*	LoadFileToTextHandle()
	Reads in the entire contents of the file at 'pathname' and copies
	it to the existing TEHandle th. 
	Returns OK on success, ABORT if the parameters from the caller
	are bad, or MISSED if there was an error.
 */

int LoadFileToTextHandle(int w,char* pathname,TEHandle th) {
	int result;
	char* filecontents;
	filecontents = NULL;
	if(pathname == NULL) {
		BPPrintMessage(0,odError, "=> Err. LoadFileToTextHandle(): pathname == NULL\n");
	  return ABORT;
		}
	if(th == NULL) {
		BPPrintMessage(0,odError, "=> Err. LoadFileToTextHandle(): th == NULL\n");
	  return ABORT;
		}
	// BPPrintMessage(1,odInfo,"%s\n",pathname);
	result = OpenAndReadFile((const char*) pathname,&filecontents);
	// BPPrintMessage(1,odInfo,"%s\n",filecontents);
	if(result != OK) return result;
	result = CopyStringToTextHandle(th,filecontents);
	free(filecontents);
	filecontents = NULL;
	return result;	
	}

// 2026-12-03 Tells whether a grammar saved in live coding is waiting, without loading it:
// 0 = none, 1 = to be loaded at once, 2 = synchronised change (setting "Synchronised change"),
// to be loaded once the current item has been played (ProduceItems()) - fixed by Claude
int LiveGrammarWaiting(void) {
	char pathname[MAXNAME];
	if(strlen(LiveFolder) < 1) return 0;
	my_sprintf(pathname,"%s/_saved_grammar",LiveFolder);
	if(access(pathname,F_OK) != 0) return 0;
	my_sprintf(pathname,"%s/_sync_grammar",LiveFolder);
	if(access(pathname,F_OK) == 0) return 2;
	return 1;
	}

int ReloadGrammar(void) {
	int result;
	char pathname[MAXNAME];
	char* filecontents = NULL;
	if(strlen(LiveFolder) < 1) return FALSE;
	my_sprintf(pathname,"%s/_saved_grammar",LiveFolder);
	result = OpenAndReadFile((const char*) pathname,&filecontents);
	// BPPrintMessage(1,odInfo,"%s\n",filecontents);
	if(result != OK) return FALSE;
	if(remove(pathname) != 0) BPPrintMessage(1,odError,"=> Cannot delete '_saved_grammar'\n");
	if(access(filecontents, F_OK) != 0) {
		if(strncmp(filecontents, "../", 3) == 0)
			filecontents[1] = '/';  // "../" → "./"
		}
	if(TraceLive) BPPrintMessage(1,odInfo,"👉 Loading grammar: %s\n",filecontents);
	result = LoadFileToTextHandle(wGrammar,filecontents,TEH[wGrammar]);
	free(filecontents);
	filecontents = NULL;
	my_sprintf(pathname,"%s/_sync_grammar",LiveFolder);
	result = OpenAndReadFile((const char*) pathname,&filecontents);
	// BPPrintMessage(1,odInfo,"%s\n",filecontents);
	SyncChange = FALSE;
	if(result == OK) {
		if(remove(pathname) != 0) BPPrintMessage(1,odError,"=> Cannot delete '_sync_grammar'\n");
		SyncChange = TRUE; // This new grammar needs to be synchronised
		free(filecontents);
		filecontents = NULL;
		}
	my_sprintf(pathname,"%s/_saved_alphabet",LiveFolder);
	result = OpenAndReadFile((const char*) pathname,&filecontents);
	// BPPrintMessage(1,odInfo,"%s\n",filecontents);
	if(result == OK) {
		if(remove(pathname) != 0) BPPrintMessage(1,odError,"=> Cannot delete '_saved_alphabet'\n");
		if(TraceLive) BPPrintMessage(1,odInfo,"👉 Loading alphabet: %s\n",filecontents);
		result = LoadFileToTextHandle(wAlphabet,filecontents,TEH[wAlphabet]);
		free(filecontents);
		filecontents = NULL;
		}
	CompiledAl = FALSE;
	// if(TraceLive) BPPrintMessage(1,odInfo,"👉 OK loaded grammar\n");
	return TRUE;
	}

// 2026-12-03 Copies of the grammar and alphabet texts of the last successful compilation (CompileCheck()),
// put back by CompileLiveGrammar() when a grammar loaded in live coding does not compile - fixed by Claude
static char *LastGoodGrammar = NULL, *LastGoodAlphabet = NULL;

static char* CopyOfWindowText(int w) {
	char **h;
	if(TEH[w] == NULL) return NULL;
	h = WindowTextHandle(TEH[w]);
	if(h == NULL || *h == NULL) return strdup("");
	return strdup(*h);
	}

void RememberGrammarText(void) {
	free(LastGoodGrammar);
	free(LastGoodAlphabet);
	LastGoodGrammar = CopyOfWindowText(wGrammar);
	LastGoodAlphabet = CopyOfWindowText(wAlphabet);
	}

// 2026-12-03 Compiles the grammar loaded by ReloadGrammar() in live coding. If it does not compile,
// the grammar (and alphabet) of the last successful compilation are put back and compiled again,
// so that the improvisation goes on with them. Before, the failed compilation had already reset the
// variables, flags and alphabet shared with 'Gram', which still held the previous rules - fixed by Claude
int CompileLiveGrammar(void) {
	int r;
	CompiledGr = FALSE;
	FirstGrammar = FALSE;
	r = CompileCheck();
	if(r == OK) return OK;
	if(r == ABORT || r == EXIT || Panic) return r;
	if(LastGoodGrammar == NULL) {
		BPPrintMessage(1,odError,"=> The new grammar could not be compiled, and no previous grammar is available\n");
		return r;
		}
	if(N_err > 0) BPPrintMessage(1,odError,"=> The new grammar could not be compiled (%ld error%s): the improvisation goes on with the previous grammar\n",(long)N_err,N_err > 1 ? "s" : "");
	else BPPrintMessage(1,odError,"=> The new grammar could not be compiled: the improvisation goes on with the previous grammar\n");
	if(CopyStringToTextHandle(TEH[wGrammar],LastGoodGrammar) != OK) return ABORT;
	if(LastGoodAlphabet != NULL && TEH[wAlphabet] != NULL
		&& CopyStringToTextHandle(TEH[wAlphabet],LastGoodAlphabet) != OK) return ABORT;
	CompiledGr = CompiledAl = FALSE;
	r = CompileCheck();
	if(r != OK) BPPrintMessage(1,odError,"=> Err. CompileLiveGrammar(): the previous grammar could not be compiled again\n");
	return r;
	}

int OpenAndReadFile(const char* pathname,char** buffer) {
	FILE *fin;
	int result;
	char line[MAXLIN];
	long pos;
	if(pathname == NULL) {
		BPPrintMessage(0,odError, "=> Err. LoadFileToTextHandle(): pathname == NULL\n");
	  return MISSED;
		}
	if(pathname[0] == '\0') {
		BPPrintMessage(0,odError, "=> Err. LoadFileToTextHandle(): pathname is empty\n");
	  return MISSED;
		}
	fin = my_fopen(FALSE,pathname,"r");
	if(!fin) {
	//	BPPrintMessage(0,odError, "=> Could not open file for reading: %s\n", pathname);
		return MISSED;
		}
//	BPPrintMessage(0,odInfo, "Opened file: %s\n", pathname);
	*buffer = NULL;
	size_t bufferLength = 0;
	int i = 0;
	pos = ZERO;;
	while(fgets(line, sizeof(line),fin) != NULL) {
		remove_carriage_returns(line);
		if(strlen(line) == 0) continue;
		i++;
  //      BPPrintMessage(0,odInfo, "line[%d] (%d) = %s\n",i,utf8_strsize(line),line);
		size_t lineSize = strlen(line); // 2026-11-27 Not utf8_strsize(): fgets() cuts lines longer than MAXLIN, possibly within a UTF-8 character, whose lead byte was then counted for its full size: the copy included the terminating '\0', which ended the text (e.g. a data item cut at a "—" of its comments) - fixed by Claude
		char* newBuffer = realloc(*buffer, bufferLength + lineSize + 2); // +1 for '\n' and +1 for '\0'
		if(newBuffer == NULL) {
			// Handle allocation failure; clean up and exit
			BPPrintMessage(0,odError, "=> Failed to allocate memory for buffer\n");
			return MISSED;
			}
		*buffer =  newBuffer;
		memcpy(*buffer + bufferLength, line, lineSize);
		bufferLength += lineSize;
		}
	if(bufferLength > 0)
		(*buffer)[bufferLength] = '\0'; // Null-terminate the block
	else *buffer = strdup(""); // Handle empty file case
//	BPPrintMessage(0,odInfo,"OK reading\n");
	my_fclose(fin);
	return OK;
	}


FILE* my_fopen(int check, const char* path, const char* mode) {
	char thismode[3];
	if(strcmp(mode,"r") == 0) strcpy(thismode,"rb");
	else strcpy(thismode,mode);
	char convertedPath[4096];  // Buffer to store the converted path
	FILE* file;
	if(path == NULL) {
		BPPrintMessage(0,odError, "=> Err. in my_fopen(). path == NULL\n");
		return NULL;
		}
	strcpy(convertedPath,path);
	convert_path(convertedPath);  // Change backslashes to normal
	struct stat file_stat;
	file = fopen(convertedPath,thismode);
	if(file == NULL) {
		if(check) BPPrintMessage(0,odError, "=> Failed to open: %s in '%s' mode. Error: %s\n",convertedPath, thismode, strerror(errno));
		}
	else if(strcmp(mode,"w") == 0 || strcmp(mode,"wb") == 0 || strcmp(mode,"a+") == 0) {
		if(stat(convertedPath, &file_stat) == 0) {
			if((file_stat.st_mode & 0775) != 0775) {
				int result = chmod(convertedPath,0775);
				if(result != 0)
					BPPrintMessage(0,odError,"=> Error chmod 775 after opening %s. %s\n",convertedPath, strerror(errno));
				}
			}
		}
	return file;
	}

int my_fclose(FILE *file) {
	int result;
	if(file == NULL) {
   //     BPPrintMessage(0,odError, "=> Attempt to close a NULL file pointer\n");
		return OK;
		}
	result = fflush(file);
	if(result != 0) {
	 //   BPPrintMessage(0,odError, "=> Error #%d flushing a file\n, result");
		fclose(file);
		file = NULL;
		return ABORT;
		}
	result = fclose(file);
	if(result != 0 && !Panic) {
	 //   BPPrintMessage(0,odError, "=> Error #%d closing a file\n, result");
		return ABORT;
		}
	file = NULL;
	return OK;
	}


FILE* OpenOutputFile(OutFileInfo* finfo, const char* mode) {
	// Opens the file controlled by an OutFileInfo struct.
	finfo->fout = my_fopen(1,finfo->name, mode);
	if(finfo->fout != NULL)  finfo->isOpen = TRUE;
	return finfo->fout;
	}


void CloseOutputFile(OutFileInfo* finfo) {
	// Closes the file controlled by an OutFileInfo struct.
	int result;
	if(finfo->isOpen && finfo->fout != NULL) {
		result = my_fclose(finfo->fout);
		finfo->fout = NULL;
		finfo->isOpen = FALSE;
		}
/*	result = chmod(finfo->name,0777);
	if(result != 0) {
		BPPrintMessage(0,odError,"=> Err chmod() after closing %s\n",finfo->name);
		return;
		} */
	return;
	}

void CloseOutputDestination(int dest, BPConsoleOpts* opts, outfileidx_t fileidx) {
	// Cleans up an output destination and closes any file associated with it.
	if(opts->outputFiles[fileidx].isOpen)	{
		BPPrintMessage(0,odInfo, "Closing file: %s\n", opts->outputFiles[fileidx].name);
		CloseOutputFile(&(opts->outputFiles[fileidx]));
		SetOutputDestinations(dest, NULL);
		}
	return;
	}

int PrepareProdItemsDestination(BPConsoleOpts* opts) {
//	FILE *fout;
	// prepare output file if requested
	if(opts->displayItems && opts->outputFiles[ofiProdItems].name != NULL)	{
		BPPrintMessage(1,odInfo,"Creating output file %s\n",opts->outputFiles[ofiProdItems].name);
		strcpy(OutFileName,opts->outputFiles[ofiProdItems].name);
		outPtr = OpenOutputFile(&(opts->outputFiles[ofiProdItems]),"w");
		if(!outPtr) {
			BPPrintMessage(0,odError, "=> Could not open file for output %s\n", opts->outputFiles[ofiProdItems].name);
			return MISSED;
			}
		SetOutputDestinations(odDisplay,outPtr);
		}
	return OK;
	}

int PrepareTraceDestination(BPConsoleOpts* opts) {
	FILE *fout;
	char output[MAXNAME];
	// prepare trace output file if requested
	NoTracePath = TRUE;
	if(opts->outputFiles[ofiTraceFile].name != NULL) {
		fout = OpenOutputFile(&(opts->outputFiles[ofiTraceFile]), "w");
		if(!fout) {
			BPPrintMessage(0,odError, "=> Could not create trace file %s\n", opts->outputFiles[ofiTraceFile].name);
			return MISSED;
			}
		SetOutputDestinations(odTrace,fout);
		BPPrintMessage(0,odInfo, "Creating trace file: %s\n",opts->outputFiles[ofiTraceFile].name);
		extract_and_append((char*) opts->outputFiles[ofiTraceFile].name,output);
		strcpy(LiveFolder,output);
		if(path_exists(output))
			BPPrintMessage(0,odInfo, "Checking live folder: %s\n",LiveFolder);
		else {
			BPPrintMessage(0,odError,"=> Live coding won't work as this folder is missing (your interface might need an upgrade): %s\n",LiveFolder);
			strcpy(LiveFolder,"");
			LiveGrammar = LiveSettings = FALSE;
			}
		NoTracePath = FALSE;
	//	BPPrintMessage(1,odInfo,"@@@ LiveFolder = %s\n",LiveFolder);
		}
	return OK;
	}

int PrepareWeightsDestination(BPConsoleOpts* opts) {
	FILE *fout;
	char output[MAXNAME];
	if(opts->outputFiles[ofiWeightsFile].name != NULL) {
		if(LearnFromWeights) {
			weightPtr = OpenOutputFile(&(opts->outputFiles[ofiWeightsFile]),"r");
			if(weightPtr != NULL) {
				GetWeightsFromFile();
				fclose(weightPtr);
				}
			}
		weightPtr = OpenOutputFile(&(opts->outputFiles[ofiWeightsFile]),"w");
		if(!weightPtr) {
			BPPrintMessage(0,odError, "=> Could not create weights file %s\n", opts->outputFiles[ofiWeightsFile].name);
			return MISSED;
			}
		SetOutputDestinations(odWeights,weightPtr);
		BPPrintMessage(0,odInfo,"Creating new weights file: %s\n",opts->outputFiles[ofiWeightsFile].name);
		WeightsFileExists = TRUE;
		}
	return OK;
	}

// Utility functions

void extract_and_append(char* input, char* output) {
	char *ptr = input;
	int count = 0;
	// Find the position of the third occurrence of '_'
	while (*ptr && count < 3) {
		if(*ptr == '_') count++;
		if(count < 3) ptr++; // Move pointer forward until the third '_'
		}
	// Copy up to the third '_'
	size_t length = ptr - input;
	strncpy(output, input, length);
	output[length] = '\0'; // Null terminate the new string
	// Append "_live"
	strcat(output,"_live");
	}

// Function to check if a file or directory exists
int path_exists(char *path) {
	struct stat buffer;
	return (stat(path, &buffer) == 0); // Returns 1 if exists, 0 otherwise
	}

// 2026-12-03 Path and base name of images for option --images: ImagesFolder/NAME,
// NAME being the name of the grammar or data file without folder, prefix or extension. Returns a malloc'ed string.
char* ImagesBaseName(void) {
	const char *source, *p;
	char name[MAXLIN], *result;
	size_t len;
	int i;

	source = PlaySelectionOn ? gOptions.inputFilenames[wData] : gOptions.inputFilenames[wGrammar];
	if(source == NULL) source = gOptions.inputFilenames[wGrammar];
	if(source == NULL) source = gOptions.inputFilenames[wData];
	if(source == NULL) source = "bp";
	p = strrchr(source,'/');
	if(p == NULL) p = strrchr(source,'\\');
	if(p != NULL) source = p + 1;
	if(strncmp(source,"-gr.",4) == 0 || strncmp(source,"-da.",4) == 0) source += 4;
	strncpy(name,source,MAXLIN - 1);
	name[MAXLIN - 1] = '\0';
	len = strlen(name);
	if(len > 5 && (strcmp(name + len - 5,".bpgr") == 0 || strcmp(name + len - 5,".bpda") == 0)) name[len - 5] = '\0';
	else if(len > 4 && strcmp(name + len - 4,".txt") == 0) name[len - 4] = '\0';
	for(i = 0; name[i] != '\0'; i++) if(isspace((unsigned char)name[i])) name[i] = '_';
	if(name[0] == '\0') strcpy(name,"bp");
	result = malloc(strlen(ImagesFolder) + strlen(name) + 2);
	if(result == NULL) return NULL;
	sprintf(result,"%s/%s",ImagesFolder,name);
	return result;
	}

// Returns TRUE if string s is an integer, otherwise FALSE.
int isInteger(const char* s) {
	int i = 0;
	if(s[i] != '-' && s[i] != '+' && !isdigit(s[i])) return FALSE;
	while(s[++i] != '\0') {
		if(!isdigit(s[i])) return FALSE;
		}
	return TRUE;
	}

int StopWaiting(int key,char ch) {
	// Returns TRUE if the event ended a wait instruction, otherwise FALSE
	unsigned long time_now,thisscripttime;
	int j;
	if(CsoundRT) time_now = CsRTScriptTime(); // note 20 (real-time Csound)
	else if(FirstNoteOn) {
		if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"time_now = 0L in HandleInputEvent()\n");
		time_now = 0L;
		}
	else time_now = getClockTime() - initTime; // microseconds
	if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"Received MIDI event %d date %ld ms, checking %d script(s)\n",key,time_now / 1000L,Jinscript);
	for(j=1; j <= Jinscript; j++) {
		if(((*p_INscript)[j]).chan == -1) { // This is a deactivated instruction
	//		if(j == Jinscript) Jinscript = 0; // No need to try this later
			continue;
			}
		if(TraceMIDIinteraction && key > 0) BPPrintMessage(0,odInfo,"[%d] Instruction %d time_now = %ld ms, waiting for MIDI event %d, this script date = %ld ms\n",j,((*p_INscript)[Jinscript]).scriptline, time_now / 1000L, ((*p_INscript)[j]).key, (((*p_INscript)[j]).time + TimeStopped)/1000L);
		if(((*p_INscript)[j]).key != key) continue;
		if(key == 0 && (((*p_INscript)[j]).scriptline != 46 || ch != ' ')) continue;  // Wait for Space
		if(key == Start && ((*p_INscript)[j]).scriptline != 67) continue;
		if(key == Continue && ((*p_INscript)[j]).scriptline != 66) continue;
		if(key == Stop && ((*p_INscript)[j]).scriptline != 128) continue;
		thisscripttime = ((*p_INscript)[j]).time + TimeStopped;
		if(key == ((*p_INscript)[j]).key && WaitCanEnd(j,time_now >= thisscripttime)) {
			if(TraceMIDIinteraction) BPPrintMessage(0,odInfo,"[%d] Good real-time message %d, time_now = %ld ms\n",j,key,time_now/1000L);
			StopPlay = FALSE;
			// 2026-12-04 Shown in the window of the performance - Claude
			if(key == Start) InteractionReceived("Wait ended (MIDI Start)",FALSE);
			else if(key == Continue) InteractionReceived("Wait ended (MIDI Continue)",FALSE);
			else if(key == Stop) InteractionReceived("Wait ended (MIDI Stop)",FALSE);
			if(!CsoundRT) TimeStopped +=  1000 * MIDIsyncDelay; // Necessary to restore the timing of the next events. Real-time Csound: see CsRTScripts()
			((*p_INscript)[j]).chan = -1; // This input script is now deactivated
			return(TRUE);
			}
		else continue;
		}
	return(FALSE);
	}

int FindOutputDirectory(void) {
	OutFileInfo* finfo;
	const char *path;
	int result;
	if(!EventListOn) return(MISSED);
	finfo = &gOptions.outputFiles[ofiEventListfile];
	path = finfo->name;
	const char *slash = strrchr(path, '/');
	const char *backslash = strrchr(path, '\\');
	const char *separator;
	if(slash == NULL) separator = backslash;
	else if(backslash == NULL) separator = slash;
	else separator = (slash > backslash) ? slash : backslash;
	if(separator == NULL) {
		BPPrintMessage(0,odError,"=> Error in ExportScale(): separator is NULL\n");
		return(MISSED);
		}
	int dir_length = (int)(separator - path + 1);  /* include / or \ */
	// char directory[dir_length + 1];
	memcpy(OutputDir, path, dir_length);
	OutputDir[dir_length] = '\0';
	return(OK);
	}

int Trace(const char* mssg) {
	if(!TraceAll) return(OK);
	BPPrintMessage(1,odInfo,"@TRACE %s\n",mssg);
	int j = 24;
	BPPrintMessage(1,odInfo,"@p_CsoundInstrumentMode[%d] = %d\n",j,(*p_CsoundInstrumentMode)[j]);
	return(OK);
	}

#if !defined(_WIN64) && !defined(__BP3_WASM__)
#include <sys/select.h>
struct termios orig_termios;
void disable_raw_mode() {
	// Restore the original terminal settings
	tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
	}

void enable_raw_mode() {
	struct termios raw;
	// Get the current terminal settings
	tcgetattr(STDIN_FILENO, &orig_termios);
	// Register the disable_raw_mode to run when the program exits
	static int registered = FALSE;
	if(!registered) atexit(disable_raw_mode); // Only once: a performance may wait for the space bar several times
	registered = TRUE;
	// Start with the original settings
	raw = orig_termios;
	// Input modes: no break, no CR to NL, no parity check, no strip char, no start/stop output control
	raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
	// Output modes: disable post-processing
	raw.c_oflag &= ~(OPOST);
	// Control modes: set 8-bit chars
	raw.c_cflag |= (CS8);
	// Local modes: echoing off, canonical mode off, no signal chars, no extended functions
	raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
	// Control characters: set the read timeout to return immediately
	raw.c_cc[VMIN] = 0;
	raw.c_cc[VTIME] = 1;
	// Apply the new terminal settings
	tcsetattr(STDIN_FILENO, TCSANOW, &raw);
	}
#endif

static int StdinIsTerminal(void) {
#if defined(_WIN64)
	// _isatty() is also TRUE for the NUL device, which the web server gives as standard input: only a real console has a console mode
	DWORD mode;
	return GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE),&mode) != 0;
#elif !defined(__BP3_WASM__)
	return isatty(STDIN_FILENO);
#else
	return FALSE;
#endif
	}

static int KeyboardSpace(void) {
	// Returns TRUE if the space bar has been pressed in the terminal running the console, without waiting
#if defined(_WIN64)
	if(!StdinIsTerminal()) return FALSE;
	while(_kbhit()) {
		if(_getch() == ' ') return TRUE;
		}
#elif !defined(__BP3_WASM__)
	char ch;
	fd_set fds;
	struct timeval tv;
	if(!isatty(STDIN_FILENO)) return FALSE;
	for(;;) {
		FD_ZERO(&fds);
		FD_SET(STDIN_FILENO,&fds);
		tv.tv_sec = tv.tv_usec = 0;
		if(select(STDIN_FILENO + 1,&fds,NULL,NULL,&tv) <= 0) break;
		if(read(STDIN_FILENO,&ch,1) != 1) break;
		if(ch == ' ') return TRUE;
		}
#endif
	return FALSE;
	}

void DescribeWait(int instr,int key,int chan,char* line,size_t size) {
	// Appends to 'line' the description of a wait instruction other than Wait for Space, which has its own file (see CheckSpaceBar())
	// Several waits starting at the same date are joined with "or", since any of them ends the wait
	char what[200], note[100];
	switch(instr) {
		case 97: // Wait for a note
			PrintThisNote(0,key,chan,0,note);
			my_sprintf(what,"note %s",note);
			break;
		case 67: strcpy(what,"MIDI Start"); break;
		case 66: strcpy(what,"MIDI Continue"); break;
		case 128: strcpy(what,"MIDI Stop"); break;
		case 47: strcpy(what,"ever (only STOP can end it)"); break;
		default: return;
		}
	if(strstr(line,what) != NULL) return; // Already there
	if(line[0] != '\0') strncat(line," or ",size - strlen(line) - 1);
	strncat(line,what,size - strlen(line) - 1);
	return;
	}

void ShowWait(char* line) {
	// Called when the performance stops on wait instructions described by DescribeWait() (2026-11-28).
	// Creates the '_wait' file with the text of 'line', which time_poll.php sends to produce.php, so that the window of the performance displays it.
	// The file is deleted by CheckWaitEnd() as soon as the performance resumes.
	FILE* ptr;
	if(line[0] == '\0' || strlen(WaitfileName) == 0) return;
	ptr = my_fopen(1,WaitfileName,"w");
	if(ptr == NULL) return;
	fprintf(ptr,"%s\n",line);
	my_fclose(ptr);
	WaitShown = TRUE;
	return;
	}

// 2026-12-04 Messages received from the MIDI input and performed (interaction files), displayed by the window of the performance:
// ShowInteractionReceived(), called by ListenToEvents() in the main thread, writes them to the '_received' file as "NUMBER<tab>TEXT", read by time_poll.php.
// InteractionReceived(text,frequent) is called by the MIDI thread:
// - values of controllers (K values, tempo: 'frequent'), which may arrive dozens of times per second: only the latest text is kept, and written at most once every
//   RECEIVEDINTERVAL ms, the first one at once, then the latest one received during the interval, so that the final position of a pedal is shown;
// - other tasks (keys: Mute, Start play...): queued and all written in turn, at least RECEIVEDSTAY ms apart, so that the browser, polling every 200 ms, sees each one - Claude
#define RECEIVEDINTERVAL 2000
#define RECEIVEDSTAY 500
#define RECEIVEDQUEUE 16
static char ReceivedText[200] = {0};
static volatile unsigned long ReceivedSeq = 0L; // Odd while ReceivedText is being changed
static char ReceivedQueue[RECEIVEDQUEUE][200];
static volatile int ReceivedIn = 0, ReceivedOut = 0;
static volatile int ReceivedQuiet = FALSE;

void InteractionReceivedQuiet(int on) {
	// 2026-12-17 Values of controllers not shown while the positions of the faders are read (one message for all, ControllerSysExReceived())
	ReceivedQuiet = on;
	return;
	}

void InteractionReceived(const char* text,int frequent) {
	int next;
	char labelled[200];
	const char* paren;
	if(OSCInputDispatching() && (paren = strrchr(text,'(')) != NULL && strncmp(paren,"(OSC",4) != 0) {
		// 2026-12-19 A message received by OSC input (OSCInput.c): "Mute ON (OSC C6 channel 15)" - Claude
		snprintf(labelled,sizeof(labelled),"%.*sOSC %s",(int)(paren - text + 1),text,paren + 1);
		text = labelled;
		}
	if(frequent) {
		if(ReceivedQuiet) return;
		ReceivedSeq++;
		strncpy(ReceivedText,text,sizeof(ReceivedText) - 1);
		ReceivedText[sizeof(ReceivedText) - 1] = '\0';
		ReceivedSeq++;
		return;
		}
	next = (ReceivedIn + 1) % RECEIVEDQUEUE;
	if(next == ReceivedOut) return; // Queue full: this message is not displayed
	strncpy(ReceivedQueue[ReceivedIn],text,sizeof(ReceivedQueue[0]) - 1);
	ReceivedQueue[ReceivedIn][sizeof(ReceivedQueue[0]) - 1] = '\0';
	ReceivedIn = next;
	return;
	}

void ShowInteractionReceived(void) {
	static unsigned long shownseq = 0L, number = 0L;
	static UInt64 lastwrite = 0, lastfrequent = 0;
	unsigned long seq;
	UInt64 now;
	char text[200];
	FILE* ptr;

	if(strlen(ReceivedfileName) == 0) return;
	now = getClockTime() / 1000; // ms
	if(lastwrite > 0 && now < lastwrite + RECEIVEDSTAY) return;
	if(ReceivedOut != ReceivedIn) { // A task
		strcpy(text,ReceivedQueue[ReceivedOut]);
		ReceivedOut = (ReceivedOut + 1) % RECEIVEDQUEUE;
		}
	else { // The value of a controller
		seq = ReceivedSeq;
		if(seq == shownseq || (seq % 2L) == 1L) return; // Nothing new, or being written by the MIDI thread
		if(lastfrequent > 0 && now < lastfrequent + RECEIVEDINTERVAL) return;
		strcpy(text,ReceivedText);
		if(ReceivedSeq != seq) return; // Changed while copying: next time
		shownseq = seq;
		lastfrequent = now;
		}
	ptr = my_fopen(1,ReceivedfileName,"w");
	if(ptr == NULL) return;
	// The number tells the browser that this is a new message, even with the same text
	fprintf(ptr,"%lu\t%s\n",++number,text);
	my_fclose(ptr);
	lastwrite = now;
	return;
	}

void CheckWaitEnd(void) {
	// Called by ListenToEvents(): deletes the '_wait' file created by ShowWait() once the performance has resumed
	if(!WaitShown || StopPlay) return;
	WaitShown = FALSE;
	if(strlen(WaitfileName) > 0) remove(WaitfileName);
	return;
	}

void CheckSpaceBar(void) {
	// Called by ListenToEvents() while WaitForSpace is set by _script(Wait for Space).
	// The space bar is read without waiting, either in the window of the performance (produce.php
	// creates the '_space' file) or in the terminal running the console.
	// Previously, the console read its standard input, which blocked it, and the interface could not send it a key. Fixed 2026-11-26 by Claude
	static int waiting = FALSE;
	int found;
	FILE* ptr;

	if(!WaitForSpace) {
		if(waiting) {
			waiting = FALSE;
			if(strlen(WaitSpacefileName) > 0) remove(WaitSpacefileName);
#if !defined(_WIN64) && !defined(__BP3_WASM__)
			if(isatty(STDIN_FILENO)) disable_raw_mode();
#endif
			}
		return;
		}
	if(!waiting) {
		if(strlen(SpacefileName) == 0 && !StdinIsTerminal() && !OSCInputOn()) { // 2026-12-19 Or the OSC message /bp/space
			BPPrintMessage(0,odError,"=> The space bar can't be read in this environment (no terminal and no option --traceout). Instruction _script(Wait for Space) is ignored\n");
			WaitForSpace = FALSE;
			StopWaiting(0,' ');
			return;
			}
		waiting = TRUE;
		if(strlen(SpacefileName) > 0) {
			remove(SpacefileName); // A space bar pressed before the wait doesn't count
			ptr = my_fopen(1,WaitSpacefileName,"w"); // Reports an error if the file can't be created
			if(ptr != NULL) {
				fprintf(ptr,"waiting\n");
				my_fclose(ptr);
				BPPrintMessage(0,odInfo,"Created file telling the interface to wait for the space bar: %s\n",WaitSpacefileName);
				}
			BPPrintMessage(0,odInfo,"The space bar will be read in file: %s\n",SpacefileName);
			}
		else if(StdinIsTerminal()) BPPrintMessage(0,odInfo,"The space bar can only be typed in the terminal (no trace path)\n");
		if(StdinIsTerminal()) BPPrintMessage(0,odInfo,"The space bar may also be typed in the terminal\n");
		if(OSCInputOn()) BPPrintMessage(0,odInfo,"The OSC message /bp/space also ends this wait\n");
#if !defined(_WIN64) && !defined(__BP3_WASM__)
		if(isatty(STDIN_FILENO)) {
			enable_raw_mode();
			KeyboardSpace(); // Ignore keys pressed before the wait
			}
#endif
		BPPrintMessage(0,odInfo,"👉 Waiting for the space bar\n");
		return;
		}
	found = FALSE;
	if(strlen(SpacefileName) > 0) {
		ptr = my_fopen(0,SpacefileName,"r");
		if(ptr != NULL) {
			my_fclose(ptr);
			remove(SpacefileName);
			found = TRUE;
			}
		}
	if(!found) found = KeyboardSpace();
	if(!found) found = OSCInputSpaceTaken(); // 2026-12-19 Message /bp/space received by OSC input - Claude
	if(!found) return;
	BPPrintMessage(0,odInfo,"👉 The space bar has been pressed\n");
	WaitForSpace = FALSE;
	CheckSpaceBar(); // End of the wait
	StopWaiting(0,' ');
	return;
	}
