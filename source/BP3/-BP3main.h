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

#ifndef BP3_MAIN_H
#define BP3_MAIN_H

/* #if  defined(__POWERPC) && !TARGET_API_MAC_CARBON_FORGET_THIS
QDGlobals Qd;
#endif

GWorldPtr gMainGWorld;
GDHandle gCurDev; */

int Version = 31;
long NumberMessages;

// ProcessSerialNumber PSN; 
long MemoryUsed,MemoryUsedInit,MaxMemoryUsed,MaxHandles,
	SessionTime;
int CheckMem;


// FIXME: figure out how to completely remove TempMemoryUsed (& FixedMaxQuantization?)
int EmergencyExit,FixedMaxQuantization,TraceMemory,
	EventState,Beta;
int MIDIsetUpTime;  // Time needed to set-up MIDI driver (ms)
int MIDIsyncDelay;  
int ScriptReceived = FALSE; // 2026-12-30 TRUE while an instruction received by MIDI or OSC is executed
int FirstNoteOn;
int LoadedScript;
int Jmessage;
// TEStyleRec** StyleHandle[WMAX];

long GramSelStart,GramSelEnd;

long eventCount,eventCountMax;
UInt64 initTime;
long ExpectedEndTime;
long ChunkEndTime; // Date (ms) of the end of the previous chunk, where the next chunk of the item starts // Expected date (ms) of the end of the real-time MIDI performance, -1 if unknown
UInt64 FirstEventTime;
MIDI_Event* eventStack;
volatile int PerformanceStopped = FALSE; // 2026-12-30 The performance is stopped by a wait or a pause, whose duration is not yet counted, see WaitCanEnd()
unsigned long EventOrder = 0L,ItemEventOrder = 0L; // 2026-12-30 Number of events stacked by SendToStack(), and its value at the start of the current item (MakeSound())
size_t MaxMIDIMessages;

// FSSpec **p_TempFSspec;

char **p_MessageMem[MAXMESSAGE],**p_HTMLchar1,**p_HTMLchar2,**p_HTMLdiacritical;
MIDIstream Stream;

node PrefixTree,SuffixTree;
char InitToken[] = "INIT:";
// Rect PictFrame;
char Mode[][MODELENGTH] = {"RND","LEFT","RIGHT"};
char NilString[][NILLENGTH] = {"nil","lambda","empty","null"};
char Reality[][6] = {"false","true"};
char Arrow[][ARROWLENGTH] = {"<->","-->","<--"};
MIDIcontrolstatus **p_Oldvalue;
char ****p_GramProcedure,****p_PerformanceControl,****p_GeneralMIDIpatch,
	****p_Diacritical,****p_HTMLdiacrList;
long MaxProc,MaxPerformanceControl;
int LoadedAlphabet,LoadedData;
INscripttype** p_INscript;
OUTscripttype** p_OUTscript;
int StopPlay,PausePlay,TraceMIDIinteraction;
unsigned long TimeStopped,Oldtimestopped;
int **p_PerfCtrlNdx,**p_GeneralMIDIpatchNdx,**p_PerfCtrlNArg,**p_ProcNdx,**p_ProcNArg;
char SubgramType[][TYPELENGTH] = {"RND","ORD","LIN","SUB","SUB1","TEM","POSLONG"};
char Code[] = {'\0','?','#','+',':',';','=','.','(',')','S','/','{','}',',','<',
	'>','?','&','&','!','*','{','}'}; // Bullet replaced with period and ... with ? by BB 2022-02-17 because of non-UTF8 compatibility. It doesn't matter since the PHP interface converts these unwanted characters.
char VersionName[][VERSIONLENGTH] = {"-","V.2.1","V.2.2","V.2.3","V.2.4","V.2.5",
	"V.2.5.1","V.2.5.2","V.2.6","BP2.6.1","BP2.6.2","BP2.6.3","BP2.7","BP2.7.1","BP2.7.2",
	"BP2.7.3","BP2.7.4","BP2.8.0","BP2.8.1","BP2.9.0","BP2.9.1","BP2.9.2","BP2.9.3","BP2.9.4",
	"BP2.9.5", "BP2.9.6beta", "BP2.9.6", "BP2.9.7beta", "BP2.9.8", "BP2.9.9", "BP2.999...", "BP3.0"};
char Arrowstring[] = "-->",GRAMstring[] = "gram#";
char Portname[][8] = {"\0","Modem","Printer"};
char ConventionString[][20] = {"ENGLISH","FRENCH","INDIAN","KEYS"};
char KeyString[] = "key#";
char Englishnote[][3] =
	{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
char Frenchnote[][5] =
	{"do","do#","re","re#","mi","fa","fa#","sol","sol#","la","la#","si"};
char Indiannote[][5] =
	{"sa","rek","re","gak","ga","ma","ma#","pa","dhak","dha","nik","ni"};
char AltEnglishnote[][3] =
	{"B#","Db","D","Eb","Fb","E#","Gb","G","Ab","A","Bb","Cb"};
char AltFrenchnote[][5] =
	{"si#","reb","re","mib","fab","mi#","solb","sol","lab","la","sib","dob"};
char AltIndiannote[][5] =
	{"ni#","sa#","re","re#","mak","ga#","pak","pa","pa#","dha","dha#","sak"};
short NameChoice[12];
char **p_Tie_event[MAXINSTRUMENTS+1],**p_Tie_note[MAXCHAN+1]; // tie after sound-object or note for its concatenation // Added by BB 2021-02-07
int **p_Missed_tie_event[MAXINSTRUMENTS+1],**p_Missed_tie_note[MAXCHAN+1]; // Added by BB 2021-02-11
int Chunk_number; // Added by BB 2021-02-11
char ****p_NoteName[MAXCONVENTIONS],****p_AltNoteName[MAXCONVENTIONS];
int **p_NoteLength[MAXCONVENTIONS],**p_AltNoteLength[MAXCONVENTIONS];
int InitThere,FirstTime,FirstGrammar,MaxScriptInstructions,KeyboardType,C4key,ProgNrFrom,TestMIDIChannel,
	CurrentMIDIprogram[MAXCHAN+1],DefaultBlockKey;
double A4freq;
time_t ProductionTime,ProductionStartTime,SessionStartTime,PhaseDiagramTime,TimeSettingTime;
UInt64 NextStop,ComputeStart; // Microseconds (getClockTime)
char FindString[256],ReplaceString[256];
char OutFileName[MAXLIN];
int RunningStatus,StrikeAgainSettings,PedalReleaseDefault,StopPauseContinue,MIDImicrotonality;
int NoteOffPass[MAXPORTS],NoteOnPass[MAXPORTS],KeyPressurePass[MAXPORTS],ControlTypePass[MAXPORTS],ProgramTypePass[MAXPORTS],
	ChannelPressurePass[MAXPORTS],PitchBendPass[MAXPORTS],SysExPass[MAXPORTS],TimeCodePass[MAXPORTS],SongPosPass[MAXPORTS],SongSelPass[MAXPORTS],TuneTypePass[MAXPORTS],EndSysExPass[MAXPORTS],ClockTypePass[MAXPORTS],StartTypePass[MAXPORTS],ContTypePass[MAXPORTS],ActiveSensePass[MAXPORTS],ResetPass[MAXPORTS];
int NoteOffIn[MAXPORTS],NoteOnIn[MAXPORTS],KeyPressureIn[MAXPORTS],ControlTypeIn[MAXPORTS],ProgramTypeIn[MAXPORTS],
	ChannelPressureIn[MAXPORTS],PitchBendIn[MAXPORTS],SysExIn[MAXPORTS],TimeCodeIn[MAXPORTS],SongPosIn[MAXPORTS],SongSelIn[MAXPORTS],
	TuneTypeIn[MAXPORTS],EndSysExIn[MAXPORTS],ClockTypeIn[MAXPORTS],StartTypeIn[MAXPORTS],ContTypeIn[MAXPORTS],
	ActiveSenseIn[MAXPORTS],ResetIn[MAXPORTS];
t_gram Gram,Gram_compile,GlossGram;
scriptcommandtype **h_Script;
fullscriptcommandtype ScriptLine;
int **h_ScriptIndex;
char *****pp_StringList,****p_StringList;
int iString,NrStrings,SizeStringList;
char ****p_Bol,****p_Patt,****p_Flagname,****p_Script,****p_Var,****p_Homo,****p_Token;
tokenbyte ***pp_Scrap,**p_Scrap,**p_Initbuff;
char **p_InitScriptLine; // Instructions of the INIT: section of the grammar, one per line (2026-12-05)
int ParamInitScript[MAXPARAMCTRL]; // 2026-12-05 Values of Kx given by 'Set parameter' in INIT:, INT_MAX if none
int InitMIDIPending = FALSE; // 2026-12-05 MIDI messages of INIT: to be sent at the start of the first item (ExecInitScript())
unsigned Seed,UsedRandom;
int TraceZouleb;
short CurrentVref,LastVref;
int ScriptW,CurrentChannel;
int imageHits;
int NumberTraceLines,OKtraceLines;
long CurrentDir,LastDir,OldModulation;
int PitchbendRange[MAXCHAN+1],DeftPitchbendRange,PitchbendRate[MAXCHAN+1],ModulationRate[MAXCHAN+1],PressRate[MAXCHAN+1],
	VolumeRate[MAXCHAN+1],VolumeControl[MAXCHAN+1],PanoramicRate[MAXCHAN+1],PanoramicControl[MAXCHAN+1],
	DeftVolume,DeftVelocity,DeftPanoramic,PanoramicController,VolumeController,SamplingRate;
char ChangedVolume[MAXCHAN+1],ChangedPanoramic[MAXCHAN+1],ChangedModulation[MAXCHAN+1],ChangedPitchbend[MAXCHAN+1],ChangedSwitch[MAXCHAN+1],
	ChangedPressure[MAXCHAN+1];
int WhichCsoundInstrumentForChannel[MAXCHAN+1],WhichCsoundInstrumentForPart[MAXPARTS+1]; // 2026-11-12 int rather than char, and parts - fixed by Claude
int Jbol,Jfunc,Jinstr,Jinscript,Joutscript,Maxinscript,Maxoutscript,iProto,Jcontrol,Jpatt,Jvar,Jflag,MaxVar,
	Jhomo,**p_VarStatus,iCsoundInstrument;
int PolyTempoTags = FALSE; // 2026-11-26 PolyMake() writes a tag T0 26 before the markers of each _tempo() (see TimeBase.c)
int FreezeWindows,StartFromOne,rtMIDI,OutCsound,OutBPdata,MustChangeInput,SmartCursor,NotSaidKpress,**p_MemGram,**p_MemRul,SaidChannel;
int CaptureSource;
FILE* CapturePtr;
Milliseconds TabfileStart;
long ProduceStackDepth,ProduceStackIndex,DisplayStackIndex,
	**p_LastStackIndex,**p_MemPos;
long **p_ItemStart,**p_ItemEnd,CompileDate,MaxComputeTime,
	ComputeTime,ItemNumber,EventNumber,TemplateNumber,Interrupted,MaxDeriv,Sel1,Sel2,AssignedTempoCsoundFile;
int Nplay,SynchroSignal,Quantize,IgnoreCase,MatchWords,
	TargetWindow,GraphicScaleP,GraphicScaleQ;
long Time_res,Quantization,MaxDeltaTime;
volatile unsigned long TimeSlice;

// these are part of the Scheduler but we need them for now - akozar
volatile char ClockOverFlow,SchedulerIsActive;
char Mute,Panic;

/* char AlertMute; */   // obsolete; only used by ErrorSound callback - 011707 - akozar

int WaitKey[MAXWAIT+1],WaitChan[MAXWAIT+1];
int WarnedBasedKey;
int force_messages;

// Variables for Csound instruments
CsoundInstrument **p_CsInstrument;
int **p_CsInstrumentIndex,**p_CsDilationRatioIndex,**p_CsAttackVelocityIndex,
	**p_CsReleaseVelocityIndex,**p_CsPitchIndex,**p_CsPitchBendStartIndex,
	**p_CsVolumeStartIndex,**p_CsPressureStartIndex,**p_CsModulationStartIndex,
	**p_CsPanoramicStartIndex,**p_CsPitchBendEndIndex,**p_CsVolumeEndIndex,
	**p_CsPressureEndIndex,**p_CsModulationEndIndex,**p_CsPanoramicEndIndex;
char ****pp_CsInstrumentName,****pp_CsInstrumentComment,**p_CsPitchFormat,****p_StringConstant;
double **p_CsPitchBend[6],**p_CsVolume[6],**p_CsPressure[6],**p_CsModulation[6],
	**p_CsPanoramic[6],**p_NumberConstant;
int ParamNameIndexToInstrument[MAXPARAMS];
int ParamNameIndexToParameter[MAXPARAMS];
int ParamIndexToIp[MAXPARAMS];
int MaxParameters;


int FileSaveMode,FileWriteMode,MIDIfileType,CsoundFileFormat;
int TraceAll;

SoundObjectInstanceParameters **p_Instance;
short **p_Articul;
objectspecs ****p_ObjectSpecs;
long **p_Flag,BufferSize,DeftBufferSize,MaxObjects;
FILE *OpenMIDIfilePtr, *EventListPtr;
FILE *UnitfilePtr,*TabfilePtr,*TsvFilePtr;
short HelpRefnum,TempRefnum,TraceRefnum,CsRefNum,CsScoreOpened,MIDIfileOpened,
	MIDIfileTrackEmpty;
int MIDIbytestate,MIDIfileTrackNumber,StepScript,TypeScript,MoreTime;
int NoteOffInputFilter,NoteOnInputFilter,KeyPressureInputFilter,ControlTypeInputFilter,ProgramTypeInputFilter,ChannelPressureInputFilter,PitchBendInputFilter,SysExInputFilter,TimeCodeInputFilter,SongPosInputFilter,SongSelInputFilter,TuneTypeInputFilter,EndSysExInputFilter,ClockTypeInputFilter,StartTypeInputFilter,ContTypeInputFilter,ActiveSenseInputFilter,ResetInputFilter;
long MidiLen_pos,**p_Tref,**p_Tpict;
dword MIDItracklength,Midi_msg;
Milliseconds OldMIDIfileTime;
unsigned long LapWait,WhenItStarted;
long long MaxOutputFileSize = DEFTMAXOUTPUTFILESIZE * 1000000LL; // bytes, set by "MaxOutputFileSize" (MB) in the settings. 2026-11-13
int ****p_Image,****p_NoteImage,MaxGram,MaxRul,SplitTimeObjects,SplitVariables,SplitLines,ExpandExpressions,WritePlayedNotes,Token,Step,SpaceOn,
	VariableOn,N_err,nstore,NumberTables,OkShowExpand,Improvize,Analyzing,ComputeWhilePlay,TransposeInput,
	TransposeValue,Varweight,MIDIcapture,Flagthere,ResetDone,BolsInGrammar,NoAlphabet,PointCsound,PointMIDI,
	**p_Ifrom,**p_Resolution,**p_CsoundInstr,**p_CsoundInstrumentMode;
int LiveGrammar,LiveSettings,TraceLive,LearnFromWeights,SyncChange,ChangedGrammar,NewGrammarWaiting,ChangedSettings;
MIDIcode ****pp_MIDIcode;
float **p_CsoundTempo;
Milliseconds ****pp_CsoundTime;
long **p_CsoundSize,**p_MIDIsize;
char **p_DefaultChannel,**p_AlphaCtrlChan,**p_AlphaCtrl,**p_Type,**p_PasteDone,
	**p_FixScale,**p_OkExpand,**p_OkCompress,**p_OkRelocate,**p_BreakTempo,
	**p_OkTransp,**p_OkArticul,**p_OkVolume,**p_OkPan,**p_OkMap,**p_OkVelocity,
	**p_ContBeg,**p_ContEnd,
	**p_CoverBeg,**p_CoverEnd,**p_TruncBeg,**p_TruncEnd,**p_PivType,**p_PivMode,
	**p_RescaleMode,**p_DelayMode,**p_ForwardMode,
	**p_ContBegMode,**p_ContEndMode,**p_CoverBegMode,**p_CoverEndMode,
	**p_TruncBegMode,**p_TruncEndMode,**p_PreRollMode,**p_PostRollMode,**p_CyclicMode,
	**p_ForceIntegerCycles,**p_StrikeAgain,**p_Spoken,
	****pp_Comment,****pp_CsoundScoreText,****p_CsoundTables;
int **p_AlphaCtrlNr,MaxCsoundTables,**p_CompiledCsoundScore;
CsoundLine ****pp_CsoundScore;
double **p_AlphaMin,**p_AlphaMax,**p_Quan,ForceRatio,Infpos1;
float **p_PivPos,**p_CyclicAfter;
long **p_Dur,****p_Seq,**p_MaxDelay,**p_MaxForward,**p_MaxBegGap,**p_MaxEndGap,
	**p_MaxCoverBeg,**p_MaxCoverEnd,**p_MaxTruncBeg,**p_MaxTruncEnd,**p_PreRoll,**p_PostRoll;
int Minconc,Maxconc;
short Maxlevel,MaxFlag,MaxScript,Jscriptline,Final,POLYconvert,
	KeepFlag,AllSolTimeSet,
	LimCompute,LimTimeSet,SkipFlag,StackFlag,PlayFromInsertionPoint,**p_SilentObject,
	Port,Portbit,MIDI;
int MaxItemsProduce,MaxItemsGraphic;
int CyclicPlay,AllowRandomize,WillRandomize,StepProduce,TraceMicrotonality,DisplayProduce,TraceProduce,TraceDetail,UseTimeLimit,
	DisplayTimeSet,StepTimeSet,UseEachSub,PlanProduce,TraceTimeSet,TraceNoteOn,ResetNotes;
int InsertGramRuleNumbers, InsertGramCorrections, InsertNewBols;
unsigned long Ptick[MAXTICKS],Qtick[MAXTICKS],GrandCycle[MAXTICKS],
	PosGrandCycle[MAXTICKS],GrandPeriod,BeatGrandCycle,BeatPosGrandCycle,
	LastCommonDate[MAXTICKS],LastCommonBeatDate;
double Pclock,Qclock,OldPclock,OldQclock,MinPclock,MaxPclock,MinQclock,MaxQclock,
	Prod,Ratio,Kpress,Pduration,Qduration;
long Infpos,Infneg,Veryneg,
	TimeMax,Nalpha,Nbytes,Tbytes2,
	MIDIinputFilterstartup,
	MIDIoutputFilterstartup,Ts,DataEnd;
unsigned long MIDIacceptFilter[MAXPORTS],MIDIpassFilter[MAXPORTS];
char MIDIchannelFilter[MAXPORTS][17],MIDIpartFilter[MAXPORTS][MAXPARTS+1],MIDIoutFilter[MAXPORTS][19];
Milliseconds **p_T;
long **p_Ppatt,**p_Qpatt;
MIDIcode **p_Code; 
char Midiportfilename[MAXNAME];
char LiveFolder[MAXNAME];
char UrlToPush[MAXLIN];
int UrlToPushGiven = FALSE; // 2026-12-30 UrlToPush was given by option --note-url, so the one of the settings file is ignored
double SpeedRange,Ke,CorrectionFactor;
unsigned long NumEventsWritten;
int DeriveFurther,DeriveFurtherKey,DeriveFurtherChan,ResetWeights,NeverResetWeights,
	ResetWeightKey,ResetWeightChan,ResetFlags,ResetControllers,AllItems,AllTemplates,JustCompiled,
	PlayKey,PlayChan,RepeatKey,RepeatChan,EndRepeatKey,EndRepeatChan,IgnoreUndefinedVariables,
	EverKey,EverChan,QuitKey,QuitChan,MuteOnKey,MuteOnChan,MuteOffKey,MuteOffChan,
	UseEachSubKey,UseEachSubChan,
	SetTimeKey,SetTimeChan,StriatedKey,StriatedChan,
	MinTclockKey,MaxTclockKey,TclockChan,SkipKey,SkipChan,NoConstraint,
	NoConstraintKey,NoConstraintChan,AgainKey,AgainChan,
	SynchronizeStart,SynchronizeStartKey,SynchronizeStartChan,SpeedCtrl,SpeedChan,
	WriteMIDIfile,WriteEventListfile,CsoundTrace,ShownBufferSize,
	ParamControl[MAXPARAMCTRL],ParamKey[MAXPARAMCTRL],ParamChan[MAXPARAMCTRL],
	ParamValue[MAXPARAMCTRL],ParamInit[MAXPARAMCTRL],SaidTooComplex,ToldSkipped,
	ParamControlChan,Newstatus,ShowMessages,ScriptSyncKey,ScriptSyncChan,
	SUBthere,DisplayItems,ShowGraphic,NoteConvention,MoreConvention,FunctionTable,
	ScriptRecOn,ScriptExecOn,DefaultVolume,LastAction,UndoWindow,
	PedalOrigin,PedalPosition,HangOn,NoRepeat,ConvertMIDItoCsound,ErrorDuration;
int NoTracePath;
TextOffset UndoPos;
long CountOn;
unsigned long WaitStartDate,WaitEndDate;
char Message[MAXLIN],TheName[MAXNAME];
char TraceOutFilePath[MAXLIN];
char DateMark[] = "Date:";
// PolyHandle p_Diagram[MAXDIAGRAM];
int Ndiagram,ObjectMode,ObjectTry;
int DiagramWindow[MAXDIAGRAM];
int Finding,Hpos;
// PicHandle NoteScalePicture,p_Picture[MAXPICT];
Rect NoteScaleRect,PictRect[MAXPICT];
int Npicture,Offscreen;
int PictureWindow[MAXPICT];
int Charstep,UndoFlag;
long ClockInitCapture;
long NumberCharsTrace, NumberCharsData, NumberInferences;
char LineBuff[MAXLIN];
char ParseMode[6];
char MIDIinputname[MAXPORTS][MAXNAME],MIDIoutputname[MAXPORTS][MAXNAME],OutputMIDIportComment[MAXPORTS][MAXNAME],InputMIDIportComment[MAXPORTS][MAXNAME];
int MIDIinput[MAXPORTS], MIDIoutput[MAXPORTS]; // In Linux, these are 'clients'. Otherwise, 'ports'.
#if defined(__linux__)
	snd_seq_t *Seq_handle = NULL;
	int Out_port[MAXPORTS],In_port[MAXPORTS];
	int MIDIinputport[MAXPORTS],MIDIoutputport[MAXPORTS];
#endif
int MaxInputPorts, MaxOutputPorts;
// Str255 PascalLine;
long DataOrigin,Tcurr,LastTime,PianorollShift;
unsigned long NextTickDate[MAXTICKS],NextBeatDate;

int Nw,LastEditWindow,LastComputeWindow,OutputWindow,ResumeStopOn;
/* WindowPtr Window[WMAX];
DialogPtr ResumeStopPtr,ResumeUndoStopPtr,MIDIkeyboardPtr;
DialogPtr PatternPtr,ReplaceCommandPtr,EnterPtr,GreetingsPtr,FAQPtr,SixteenPtr,FileSavePreferencesPtr,
	StrikeModePtr,TuningPtr,DefaultPerformanceValuesPtr,CsoundInstrMorePtr,OMSinoutPtr,MIDIprogramPtr;
DialogPtr gpDialogs[WMAX]; */
/* DialogRecord EnterDR,ReplaceCommandDR,TuningDR,DefaultPerformanceValuesDR,CsoundInstrMoreDR,PatternDR,
	MIDIprogramDR,FileSavePreferencesDR; */

TextHandle TEH[WMAX];

int linesInFolder[WMAX];
int WindowFullAlertLevel[WMAX];	// used in TextEdit build to track which alerts have been shown
// MenuHandle myMenus[MAXMENU+1];
int Buttonheight = 14;
int NewEnvironment,NewColors,ShowPianoRoll,ToldAboutPianoRoll,ShowObjectGraph,ShowAllObjects,Help;
// RGBColor CurrentColor[WMAX];
// ControlHandle vScroll[WMAX],hScroll[WMAX];
int SlideH[WMAX],SlideV[WMAX],Hmin[WMAX],Hmax[WMAX],Hzero[WMAX],
	Vmin[WMAX],Vmax[WMAX],Vzero[WMAX];
short IsHTML[WMAX],IsText[WMAX],Weird[WMAX];
char **p_FileInfo[WMAX];

// FileTypeIndexToWindowFileIndex does the reverse of gFileType below
int	FileTypeIndexToWindowFileIndex[MAXFILETYPEINDEX] = {wUnknown, wUnknown, wKeyboard, iObjects, 
		iDecisions, wGrammar, wAlphabet, wData, wInteraction, iSettings, wUnknown, iMIDIfile, 
		iWeights, wScript, wGlossary, wTimeBase, wCsoundResources, wTonality, wUnknown,
		iMidiDriver};
		
// In this section every array should contain WMAX values

int WindowTextSize[] = {10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,
									10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10};
short LockedWindow[] =	{0,0,0,1,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
short GrafWindow[] =	{0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0};
short OKvScroll[] =	{1,1,1,0,1,1,0,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,1,0,1};
short OKhScroll[] =	{0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
short OKgrow[] =		{1,1,1,0,1,1,0,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1};
short Adjustable[] =	{1,1,1,0,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};
short NeedSave[] =	{1,1,1,0,0,1,0,1,1,1,0,0,1,1,0,0,1,0,0,0,0,1,0,0,1,0,1,1,1,1,1,1,0,0,0,1,1,1,1,1};
int Freebottom[] =	{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,20,0,0,0,0,20,0,0};
short Editable[] =	{1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,1,0,0};
short HasFields[] =  	{0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,0,1,0,0,1,1,1,1,1,1,0,0,1,1,1,0,1,0}; // Note: HasFields[n] true also assumes IsDialog[n] true
short IsDialog[] =  	{0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0};
int WindowUsesThemeBkgd[] = 
				{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,1,0,1,1,0,0,0,0,0,0,0,1,0,0,0,0,1,0};

	// gFileType maps window/file index to a FileTypeIndex
short gFileType[] =   {5,6,1,1,1,1,1,7,13,0,1,1,14,8,1,1,15,19,1,1,1,2,15,15,11,9,3,1,1,1,1,1,1,1,1,16,1,1,17,18};
	// FilePrefix, FileExtension, and DocumentTypeName map window/file index to their appropriate strings
char FilePrefix[][5] = {"-gr.","-al.","\0","\0","\0","-tr.","\0","-da.",
	"+sc.","\0","\0","\0","-gl.","-in.","-wg.","\0","-tb.","-md.","\0","\0","\0","-kb.",
	"\0","\0","\0","-se.","-so.","\0","\0","\0","\0","\0","\0","\0","\0","-cs.","\0","\0","-to.","-sc."};
char FileOldPrefix[][5] = {"-gr.","-ho.","\0","\0","\0","-tr.","\0","-da.",
	"+sc.","\0","\0","\0","-gl.","-in.","-wg.","\0","-tb.","-md.","\0","\0","\0","-kb.",
	"\0","\0","\0","-se.","-mi.","\0","\0","\0","\0","\0","\0","\0","\0","-cs.","\0","\0","\0","\0"};
char FileExtension[][6] = {".bpgr",".bpal","\0","\0","\0",".bptr","\0",".bpda",
	".bpsc","\0","\0","\0",".bpgl",".bpin",".bpwg","\0",".bptb",".bpmd","\0","\0","\0",".bpkb",
	"\0","\0","\0",".bpse",".bpso","\0","\0","\0","\0","\0","\0","\0","\0",".bpcs","\0","\0",".bpto","\0"};
char FileOldExtension[][6] = {".bpgr",".bpho","\0","\0","\0",".bptr","\0",".bpda",
	".bpsc","\0","\0","\0",".bpgl",".bpin",".bpwg","\0",".bptb",".bpmd","\0","\0","\0",".bpkb",
	"\0","\0","\0",".bpse",".bpmi","\0","\0","\0","\0","\0","\0","\0","\0",".bpcs","\0","\0","\0"};
char DocumentTypeName[][21] = {"grammar","alphabet","\0","\0","\0","trace","\0","data",
	"script","\0","\0","\0","glossary","interaction","weights","decisions","time-base","MIDI driver settings",
	"\0","\0","\0","keyboard","\0","\0","MIDI","settings","sound-objects","\0","\0","\0","\0","\0","\0","\0","\0",
	"csound instruments","\0","\0","Tonality"};
	// See window and dialog indexes in BP3.h
char DeftName[][MAXNAME] = {"New Grammar","New Alphabet",
	"Start string","Message","Graphic","Trace","Info",
	"New Data","New script","Scrap","Help","Notice","New glossary","New interaction",
	"Rule weights","Time accuracy","Time base","Buffer","Find","Graphic settings","Control",
	"New Keyboard","Script","Metronom","\0","\0","New prototypes",
	"\0","\0","\0","\0","Period","Csound object prototype","MIDI filter","Tick settings",
	"Csound resources","\0","\0","Tonal resource"};
	// See window and dialog indexes in -BP3.h
char WindowName[][MAXNAME] = {"Grammar","Alphabet","Start string",
	"Message","Graphic","Trace","Info",
	"Data","Script","Scrap","Help","Notice","Glossary","Interaction",
	"Rule weights","Time accuracy","Time base","Buffer","Find-replace",
	"Graphic settings","Control pannel","Keyboard","Script dialog","Tempo",
	"Computation settings","General settings","Object Prototypes",
	"Prototypes (2)","Prototypes (3)","Prototypes (4)","Prototypes (5)","Prototypes (6)",
	"Prototypes (7)","MIDI filter","Tick settings","Csound instruments","Prototypes (8)",
	"Csound tables","Tonal resource"};

// End of section

char FileName[WMAX][MAXNAME+1],CsFileName[MAXNAME+1],MIDIfileName[MAXNAME+1],
	CsoundOrchestraName[MAXNAME+1];
int MinPeriod;
// FSSpec MIDIfileSpec;
float EndFadeOut,AdvanceTime;
double CsScoreEnd = 0.; // End (seconds) of the last note written to the Csound score, used when CSOUND_SECTIONS is 0
int CsoundRT = FALSE, CsoundRTport = 0, CsoundRTMidiDelay = 46; // Real-time Csound, option "--csoundrt port", see CsoundRealTime.c
int ObjectCsPitchFormat[MAXINSTRUMENTS], ObjectCsPitchIndex[MAXINSTRUMENTS]; // 2026-11-27 Pitch format and argument of each instrument index of the '-cs' file loaded before a '-sc' file, i.e. of the Csound scores of sound-objects (-1 = unknown), see CscoreWrite()
int SuperColliderRT = FALSE, SuperColliderResource = FALSE; // SuperColliderResource: a "-sc" file has been loaded (option "-sc"), whose instrument names are SynthDef names. Real-time SuperCollider, option "--scrt port[@host]", see CsoundRealTime.c (CsoundRT is TRUE as well)
char SuperColliderHost[256] = "127.0.0.1"; // Also the host of real-time OSC
volatile int MIDIQuitRequested = FALSE, PlayAgainRequested = FALSE, MuteNotesOff = FALSE; // PlayAgainRequested: key of "IN Play again item"; MuteNotesOff: key of "IN Mute ON", sounding notes to be turned off (MaybeWait())
// 2026-12-04 MIDIQuitRequested: set by the key of "IN Quit" (HandleInputEvent(), MIDI thread), handled by stop()
int InteractionIgnored = FALSE; // 2026-12-04 Set by DoScript() for an instruction of an interaction file that has no effect in BP3, see Interaction.c
int OSCRT = FALSE; // 2026-11-21 Real-time OSC (Max, Pd...), option "--osc port[@host]", see CsoundRealTime.c (CsoundRT is TRUE as well)
int OSCCsoundPort = 0, OSCCsoundAdvance = 0; // 2026-11-29 Real-time OSC: option "--osc-csound port" also sends the score lines to a real-time Csound server on this port, started "--osc-csound-advance ms" earlier, see CsoundRealTime.c
char* OSCCsoundInstruments = NULL; // 2026-11-29 Option "--osc-csound-instr list": numbers of the instruments sent to Csound, e.g. "3,4,6" (NULL = all)
char* CsRTDumpName = NULL; // 2026-11-22 Option "--rt-dump file": with --csoundrt, --scrt or --osc, the messages are written to this file instead of being sent, without waiting for real time (regression tests), see CsoundRealTime.c
int CurrentVolume[MAXCHAN+1];
long WindowParID[WMAX],ParIDstartup,ParIDbp2;
// Str255 DeftVolName;
/* Cursor EditCursor,WatchCursor,CrossCursor,HelpCursor,KeyboardCursor,WheelCursor[4],
	FootCursor[8],DiskCursor[2]; */
int Jwheel,Jfeet,Jdisk;
int Jbutt; // Number of buttons created in dialogs
// ControlHandle Hbutt[MAXBUTT];
int CompiledGr,CompiledPt,CompiledAl,CompiledIn,CompiledCsObjects,
	CompiledRegressions,LoadedIn,LoadedGl,CompiledGl,LoadedCsoundInstruments,Interactive,
	NotFoundMetronom,NotFoundNatureTime;
int NotBPCase[MAXNOTBPCASES];
int Grammar_has_periods;
int Created[WMAX];
short TheVRefNum[WMAX],RefNumStartUp,RefNumbp2;
int Nature_of_time,UseBufferLimit,NeedAlphabet,CompleteDecisions,OkWait;
int PrototypeTickChannel,PrototypeTickKey,PrototypeTickVelocity;
int TickChannel[MAXTICKS],TickKey[MAXTICKS],TickVelocity[MAXTICKS],MuteTick[MAXTICKS],
	TickDuration[MAXTICKS],
	TickCycle[MAXTICKS],TickPosition[MAXTICKS],iTick,jTick,UseBullet,NeedZouleb;
long ThisTick[MAXTICKS][MAXBEATS];
int InitOn,SetTimeOn,ComputeOn,PolyOn,SoundOn,SelectOn,PrintOn,InputOn,ClickRuleOn,
	EnterOn,Option,CompileOn,GraphicOn,ReadKeyBoardOn,ButtonOn,LoadOn,SaveOn,PauseOn,AlertOn,
	PlaySelectionOn,PlayChunks,Create_set,LastChunk,PlayAllChunks,PlayPrototypeOn,AEventOn,ExpandOn,SelectPictureOn,EmptyBeat,TickDone;
int	FoundNote,NoCursor,MIDIfileOn,EventListOn,WaitOn,ReceivedOpenAppEvent,Oms,GotAlert,NewOrchestra,ChangedMIDIprogram;
int	ItemOutPutOn,ItemCapture,TickCapture,TickCaptureStarted,AskedAboutCsound;
int HideMessages;
double MaxTempo,InvMaxTempo,TokenLimit,InvTokenLimit;
double MaxFrac;
int HaveAppearanceManager;
int RunningOnOSX;
int WaitForSpace, WaitForEver;
short MPEnote[17], MPEold_note[17], MPEnew_note[17], MPEscale[17];
int MPEpitch[17];
long MPEreleased[17], MPEreleaseCount;
int ToldPitchbend, ToldStop;
// ControlActionUPP vScrollUPP,hScrollUPP;
// NSWReply** MIDIfileReply;
// NSWReply** CsFileReply;
// FSSpec TempSpec;
// UInt32 NumInstalledDrivers;
// BPMidiDriver** InstalledDrivers;
// DynamicMenuItem** InstalledMenuItems;

long WidthMax,HeightMax;
char PathToMidiFile[MAXLIN];
int SetMidiFileNr;
// int WeightsFileExists;

/*
typedef struct BPConsoleOpts {
	action_t	action;
	int			itemNumber;
	const char	*startString;
	const char	*midiInSource;
	const char	*midiOutDestination;
	const char	*inputFilenames[WMAX];
	OutFileInfo	outputFiles[MAXOUTFILES];
	int		useStdErr;
	int		useStartString;
	int		seedProvided;
	int		outOptsChanged;
	CLOption	displayItems;
	CLOption	writeCsoundScore;
	CLOption	writeMidiFile;
	CLOption	writeEventListFile;
	CLOption	useRealtimeMidi;
	CLOption	showProduction;
	CLOption	traceProduction;
	int			noteConvention;	
	int			midiFileFormat;	
	unsigned	seed;
} BPConsoleOpts; */

BPConsoleOpts gOptions;

#endif // BP3_MAIN_H
