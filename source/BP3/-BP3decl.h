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

#ifndef BP3_DECL_H
#define BP3_DECL_H

extern int Version;

// extern ProcessSerialNumber PSN;					
extern long MemoryUsed,MemoryUsedInit,MaxMemoryUsed,
	MaxHandles,SessionTime;
extern int CheckMem;
extern long NumberMessages;

extern int EmergencyExit,FixedMaxQuantization,
	TraceMemory,EventState,Beta;
extern int MIDIsetUpTime,MIDIsyncDelay;
extern int ScriptReceived;
extern int LoadedScript,PrototypesLoaded;
extern int Jmessage;

extern long GramSelStart,GramSelEnd;
extern int LoadedAlphabet,LoadedData;

extern char **p_MessageMem[MAXMESSAGE],**p_HTMLchar1,**p_HTMLchar2,**p_HTMLdiacritical;
extern MIDIstream Stream;

extern node PrefixTree,SuffixTree;
extern char InitToken[6];
extern char Mode[MAXMODE][MODELENGTH];
extern char NilString[MAXNIL][NILLENGTH];
extern char Reality[2][6];
extern char Arrow[MAXARROW][ARROWLENGTH];
extern MIDIcontrolstatus **p_Oldvalue;
extern char ****p_GramProcedure,****p_PerformanceControl,****p_GeneralMIDIpatch,****p_Diacritical,****p_HTMLdiacrList;
extern long MaxProc,MaxPerformanceControl;
extern int **p_PerfCtrlNArg,**p_ProcNArg,**p_PerfCtrlNdx,**p_ProcNdx,**p_GeneralMIDIpatchNdx;
extern INscripttype** p_INscript;
extern OUTscripttype** p_OUTscript;
extern unsigned long TimeStopped,Oldtimestopped;
extern int StopPlay,PausePlay,TraceMIDIinteraction;
extern char SubgramType[MAXTYPE][TYPELENGTH];
extern char Code[MAXCODE2];
extern char VersionName[MAXVERSION][VERSIONLENGTH];
extern char Arrowstring[4],GRAMstring[6];
extern char Portname[3][8];
extern char ConventionString[MAXCONVENTIONS][20];
extern char KeyString[5];
extern char Englishnote[12][3],Frenchnote[12][5],Indiannote[12][5];
extern char AltEnglishnote[12][3],AltFrenchnote[12][5],AltIndiannote[12][5];
extern short NameChoice[12];
extern char **p_Tie_event[MAXINSTRUMENTS+1],**p_Tie_note[MAXCHAN+1];
extern int **p_Missed_tie_event[MAXINSTRUMENTS+1],**p_Missed_tie_note[MAXCHAN+1];
extern int Chunk_number;
extern char ****p_NoteName[MAXCONVENTIONS],****p_AltNoteName[MAXCONVENTIONS];
extern int **p_NoteLength[MAXCONVENTIONS],**p_AltNoteLength[MAXCONVENTIONS];
extern int InitThere,FirstTime,FirstGrammar,MaxScriptInstructions,KeyboardType,C4key,ProgNrFrom,TestMIDIChannel,
	CurrentMIDIprogram[MAXCHAN+1],DefaultBlockKey;
extern double A4freq;
extern time_t ProductionTime,ProductionStartTime,SessionStartTime,PhaseDiagramTime,TimeSettingTime;
extern UInt64 NextStop,ComputeStart;
extern char FindString[256],ReplaceString[256];
extern t_gram Gram,Gram_compile,GlossGram;
extern int RunningStatus,StrikeAgainSettings,PedalReleaseDefault,StopPauseContinue,MIDImicrotonality;
extern int NoteOffPass[MAXPORTS],NoteOnPass[MAXPORTS],KeyPressurePass[MAXPORTS],ControlTypePass[MAXPORTS],ProgramTypePass[MAXPORTS],
	ChannelPressurePass[MAXPORTS],PitchBendPass[MAXPORTS],SysExPass[MAXPORTS],TimeCodePass[MAXPORTS],SongPosPass[MAXPORTS],SongSelPass[MAXPORTS],TuneTypePass[MAXPORTS],EndSysExPass[MAXPORTS],ClockTypePass[MAXPORTS],StartTypePass[MAXPORTS],ContTypePass[MAXPORTS],ActiveSensePass[MAXPORTS],ResetPass[MAXPORTS];
extern int NoteOffIn[MAXPORTS],NoteOnIn[MAXPORTS],KeyPressureIn[MAXPORTS],ControlTypeIn[MAXPORTS],ProgramTypeIn[MAXPORTS],
	ChannelPressureIn[MAXPORTS],PitchBendIn[MAXPORTS],SysExIn[MAXPORTS],TimeCodeIn[MAXPORTS],SongPosIn[MAXPORTS],SongSelIn[MAXPORTS],
	TuneTypeIn[MAXPORTS],EndSysExIn[MAXPORTS],ClockTypeIn[MAXPORTS],StartTypeIn[MAXPORTS],ContTypeIn[MAXPORTS],
	ActiveSenseIn[MAXPORTS],ResetIn[MAXPORTS];
extern scriptcommandtype **h_Script;
extern fullscriptcommandtype ScriptLine;
extern int **h_ScriptIndex;
extern char *****pp_StringList,****p_StringList;
extern int iString,NrStrings,SizeStringList;
extern char ****p_Bol,****p_Patt,****p_Flagname,****p_Script,
	****p_Var,****p_Homo,****p_Token;
extern tokenbyte ***pp_Scrap,**p_Scrap,**p_Initbuff;
extern char **p_InitScriptLine;
extern int ParamInitScript[MAXPARAMCTRL];
extern int InitMIDIPending;
extern unsigned Seed,UsedRandom;
extern int TraceZouleb;
extern short CurrentVref,LastVref;
extern int ScriptW,CurrentChannel;
extern long CurrentDir,LastDir,OldModulation;
extern unsigned long NumEventsWritten;
extern int imageHits;
extern int NumberTraceLines,OKtraceLines;
extern int PitchbendRange[MAXCHAN+1],DeftPitchbendRange,PitchbendRate[MAXCHAN+1],ModulationRate[MAXCHAN+1],PressRate[MAXCHAN+1],
	VolumeRate[MAXCHAN+1],VolumeControl[MAXCHAN+1],PanoramicRate[MAXCHAN+1],PanoramicControl[MAXCHAN+1],
	DeftVolume,DeftVelocity,DeftPanoramic,PanoramicController,VolumeController,SamplingRate;
extern char ChangedVolume[MAXCHAN+1],ChangedPanoramic[MAXCHAN+1],ChangedModulation[MAXCHAN+1],ChangedPitchbend[MAXCHAN+1],ChangedSwitch[MAXCHAN+1],
	ChangedPressure[MAXCHAN+1];
extern int WhichCsoundInstrumentForChannel[MAXCHAN+1],WhichCsoundInstrumentForPart[MAXPARTS+1];
extern int Jbol,Jinstr,Jfunc,Jinscript,Joutscript,Maxinscript,Maxoutscript,iProto,Jcontrol,Jpatt,Jvar,Jflag,
	MaxVar,Jhomo,**p_VarStatus,iCsoundInstrument;
extern int PolyTempoTags;
extern int FreezeWindows,StartFromOne,rtMIDI,OutCsound,OutBPdata,MustChangeInput,
	SmartCursor,NotSaidKpress,**p_MemGram,**p_MemRul,SaidChannel;
extern int CaptureSource;
extern FILE* CapturePtr;
extern Milliseconds TabfileStart;
extern long ProduceStackDepth,ProduceStackIndex,DisplayStackIndex,
	**p_LastStackIndex,**p_MemPos;
extern long **p_ItemStart,**p_ItemEnd,CompileDate,MaxComputeTime,
	ComputeTime,ItemNumber,EventNumber,TemplateNumber,Interrupted,MaxDeriv,Sel1,Sel2,AssignedTempoCsoundFile;
extern int Nplay,SynchroSignal,Quantize,IgnoreCase,
	MatchWords,TargetWindow,GraphicScaleP,GraphicScaleQ;
extern long Time_res,Quantization,MaxDeltaTime;
extern volatile unsigned long TimeSlice;

extern volatile char ClockOverFlow,SchedulerIsActive;
extern char Mute,Panic;
extern char *StopfileName, *PanicfileName, *PausefileName, *ContinuefileName;

// extern char AlertMute;
extern int WarnedBasedKey;
extern int force_messages;

// Variables for Csound instruments
extern CsoundInstrument **p_CsInstrument;
extern int **p_CsInstrumentIndex,**p_CsDilationRatioIndex,**p_CsAttackVelocityIndex,
	**p_CsReleaseVelocityIndex,**p_CsPitchIndex,**p_CsPitchBendStartIndex,
	**p_CsVolumeStartIndex,**p_CsPressureStartIndex,**p_CsModulationStartIndex,
	**p_CsPanoramicStartIndex,**p_CsPitchBendEndIndex,**p_CsVolumeEndIndex,
	**p_CsPressureEndIndex,**p_CsModulationEndIndex,**p_CsPanoramicEndIndex;
extern char ****pp_CsInstrumentName,****pp_CsInstrumentComment,**p_CsPitchFormat,
	****p_StringConstant;
extern double **p_CsPitchBend[6],**p_CsVolume[6],**p_CsPressure[6],**p_CsModulation[6],
	**p_CsPanoramic[6],**p_NumberConstant;
extern int ParamNameIndexToInstrument[MAXPARAMS];
extern int ParamNameIndexToParameter[MAXPARAMS];
extern int ParamIndexToIp[MAXPARAMS];
extern int MaxParameters;


extern int FileSaveMode,FileWriteMode,MIDIfileType,CsoundFileFormat;
extern int TraceAll;
extern SoundObjectInstanceParameters **p_Instance;
extern short **p_Articul;
extern objectspecs ****p_ObjectSpecs;
extern int WaitKey[MAXWAIT+1],WaitChan[MAXWAIT+1];
extern long **p_Flag,BufferSize,DeftBufferSize,MaxObjects;
extern FILE *OpenMIDIfilePtr, *EventListPtr;
extern FILE *UnitfilePtr,*TabfilePtr,*TsvFilePtr;
extern short HelpRefnum,TempRefnum,TraceRefnum,CsRefNum,CsScoreOpened,
	MIDIfileOpened,MIDIfileTrackEmpty;
extern int MIDIbytestate,MIDIfileTrackNumber,StepScript,TypeScript,MoreTime;
extern int NoteOffInputFilter,NoteOnInputFilter,KeyPressureInputFilter,ControlTypeInputFilter,ProgramTypeInputFilter,ChannelPressureInputFilter,PitchBendInputFilter,SysExInputFilter,TimeCodeInputFilter,SongPosInputFilter,SongSelInputFilter,TuneTypeInputFilter,EndSysExInputFilter,ClockTypeInputFilter,StartTypeInputFilter,ContTypeInputFilter,ActiveSenseInputFilter,ResetInputFilter;
extern long MidiLen_pos,**p_Tref,**p_Tpict;
extern dword MIDItracklength,Midi_msg;
extern Milliseconds OldMIDIfileTime;
extern unsigned long LapWait,WhenItStarted;
extern long long MaxOutputFileSize;
extern int ****p_Image,****p_NoteImage,MaxGram,MaxRul,SplitTimeObjects,SplitVariables,SplitLines,ExpandExpressions,WritePlayedNotes,Token,Step,
	SpaceOn,
	VariableOn,N_err,nstore,NumberTables,OkShowExpand,Improvize,Analyzing,ComputeWhilePlay,Varweight,MIDIcapture,
	TransposeInput,TransposeValue,
	Flagthere,ResetDone,BolsInGrammar,NoAlphabet,**p_Ifrom,PointCsound,PointMIDI,
	**p_Resolution,
	**p_CsoundInstr,**p_CsoundInstrumentMode;
extern int LiveGrammar,LiveSettings,SyncChange,TraceLive,LearnFromWeights,ChangedGrammar,NewGrammarWaiting,ChangedSettings;
extern MIDIcode ****pp_MIDIcode;
extern float **p_CsoundTempo;
extern Milliseconds ****pp_CsoundTime;
extern long **p_CsoundSize,**p_MIDIsize;
extern char **p_DefaultChannel,**p_PasteDone,
	**p_AlphaCtrl,**p_Type,**p_FixScale,**p_OkExpand,**p_OkCompress,**p_OkRelocate,
	**p_BreakTempo,
	**p_OkTransp,**p_OkArticul,**p_OkVolume,**p_OkPan,**p_OkMap,**p_OkVelocity,
	**p_ContBeg,**p_ContEnd,**p_CoverBeg,**p_CoverEnd,**p_TruncBeg,**p_TruncEnd,
	**p_PivType,**p_PivMode,**p_RescaleMode,**p_DelayMode,**p_ForwardMode,
	**p_ContBegMode,**p_ContEndMode,**p_CoverBegMode,**p_CoverEndMode,
	**p_TruncBegMode,**p_TruncEndMode,**p_PreRollMode,**p_PostRollMode,
	**p_CyclicMode,**p_ForceIntegerCycles,**p_StrikeAgain,**p_Spoken,
	****pp_Comment,****pp_CsoundScoreText,****p_CsoundTables;
extern int **p_AlphaCtrlNr,**p_AlphaCtrlChan,MaxCsoundTables,**p_CompiledCsoundScore;
extern CsoundLine ****pp_CsoundScore;
extern double **p_AlphaMin,**p_AlphaMax,**p_Quan,ForceRatio,Infpos1;
extern float **p_PivPos,**p_CyclicAfter;
extern long **p_Dur,****p_Seq,**p_MaxDelay,**p_MaxForward,**p_PreRoll,**p_PostRoll,
	**p_MaxBegGap,**p_MaxEndGap,
	**p_MaxCoverBeg,**p_MaxCoverEnd,**p_MaxTruncBeg,**p_MaxTruncEnd;
extern int Minconc,Maxconc;
extern short Maxlevel,MaxFlag,MaxScript,PlayFromInsertionPoint,**p_SilentObject,
	Jscriptline,Final,POLYconvert,
	KeepFlag,AllSolTimeSet,
	LimCompute,LimTimeSet,SkipFlag,StackFlag,Port,Portbit,
	MIDI;
extern int MaxItemsProduce,MaxItemsGraphic;
extern int CyclicPlay,AllowRandomize,WillRandomize,StepProduce,TraceMicrotonality,DisplayProduce,UseTimeLimit,
	DisplayTimeSet,StepTimeSet,TraceProduce,TraceDetail,UseEachSub,PlanProduce,TraceTimeSet,TraceNoteOn,ResetNotes;
extern int InsertGramRuleNumbers, InsertGramCorrections, InsertNewBols;
extern unsigned long Ptick[MAXTICKS],Qtick[MAXTICKS],GrandCycle[MAXTICKS],
	PosGrandCycle[MAXTICKS],GrandPeriod,BeatGrandCycle,BeatPosGrandCycle,
	LastCommonDate[MAXTICKS],LastCommonBeatDate;
extern double Pclock,Qclock,OldPclock,OldQclock,MinPclock,MaxPclock,
	MinQclock,MaxQclock,Prod,Ratio,Kpress,Pduration,Qduration;
extern long Infpos,Infneg,Veryneg,
	TimeMax,Nalpha,Nbytes,Tbytes2,MIDIinputFilterstartup,
	MIDIoutputFilterstartup,Ts,DataEnd;
extern unsigned long MIDIacceptFilter[MAXPORTS],MIDIpassFilter[MAXPORTS];
extern char MIDIchannelFilter[MAXPORTS][17],MIDIpartFilter[MAXPORTS][MAXPARTS+1],MIDIoutFilter[MAXPORTS][19];
extern Milliseconds **p_T;
extern long **p_Ppatt,**p_Qpatt;
extern MIDIcode **p_Code;
extern char Midiportfilename[MAXNAME];
extern char LiveFolder[MAXNAME];
extern char UrlToPush[MAXLIN];
extern int UrlToPushGiven;

extern double SpeedRange,Ke,CorrectionFactor;

extern int DeriveFurther,DeriveFurtherKey,DeriveFurtherChan,ResetWeights,NeverResetWeights,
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
extern int NoTracePath;
extern TextOffset UndoPos;
extern long CountOn;
extern unsigned long WaitStartDate,WaitEndDate;
extern char Message[MAXLIN],TheName[MAXNAME];
extern char TraceOutFilePath[MAXLIN];
extern char ImagesFolder[MAXLIN];
extern char DateMark[6];
// extern PolyHandle p_Diagram[MAXDIAGRAM];
extern int Ndiagram,ObjectMode,ObjectTry;
extern int DiagramWindow[MAXDIAGRAM];
extern int Finding,Hpos;
// extern PicHandle NoteScalePicture,p_Picture[MAXPICT];
extern Rect NoteScaleRect,PictRect[MAXPICT];
extern int Npicture,Offscreen;
extern int PictureWindow[MAXPICT];
extern int Charstep,UndoFlag;
extern long ClockInitCapture;
extern long NumberCharsTrace, NumberCharsData, NumberInferences;
extern char LineBuff[MAXLIN];
extern char ParseMode[6];
extern char MIDIinputname[MAXPORTS][MAXNAME],MIDIoutputname[MAXPORTS][MAXNAME],OutputMIDIportComment[MAXPORTS][MAXNAME],InputMIDIportComment[MAXPORTS][MAXNAME];
extern int MIDIinput[MAXPORTS], MIDIoutput[MAXPORTS];
#if defined(__linux__)
	extern snd_seq_t* Seq_handle;
	extern int Out_port[MAXPORTS],In_port[MAXPORTS];
	extern int MIDIinputport[MAXPORTS],MIDIoutputport[MAXPORTS];
#endif
extern int MaxInputPorts, MaxOutputPorts;
extern char PadLightOutput[MAXPORTS];
extern char MIDIinputMissing[MAXPORTS], MIDIoutputMissing[MAXPORTS]; // 2026-12-20 MIDIdriver.c
extern char ControllerOutput[MAXPORTS];
// extern Str255 PascalLine;

extern long Tcurr,LastTime,DataOrigin,PianorollShift;
extern unsigned long NextTickDate[MAXTICKS],NextBeatDate;

extern int Nw,LastEditWindow,LastComputeWindow,OutputWindow,ResumeStopOn;
// extern WindowPtr Window[WMAX];
// extern DialogPtr ResumeStopPtr,ResumeUndoStopPtr,MIDIkeyboardPtr;
/* extern DialogPtr PatternPtr,ReplaceCommandPtr,EnterPtr,GreetingsPtr,FAQPtr,SixteenPtr,FileSavePreferencesPtr,
	StrikeModePtr,TuningPtr,DefaultPerformanceValuesPtr,CsoundInstrMorePtr,OMSinoutPtr,MIDIprogramPtr; */
// extern DialogPtr gpDialogs[WMAX];
/*extern DialogRecord EnterDR,ReplaceCommandDR,TuningDR,DefaultPerformanceValuesDR,CsoundInstrMoreDR,
	MIDIprogramDR,PatternDR,FileSavePreferencesDR; */

extern TextHandle TEH[WMAX];

extern int linesInFolder[WMAX];
extern int WindowFullAlertLevel[WMAX];
// extern MenuHandle myMenus[MAXMENU+1];
extern int Buttonheight;
extern int NewEnvironment,NewColors,ShowPianoRoll,ToldAboutPianoRoll,ShowObjectGraph,ShowAllObjects,Help;
/* extern RGBColor CurrentColor[WMAX];
extern ControlHandle vScroll[WMAX],hScroll[WMAX]; */
extern int SlideH[WMAX],SlideV[WMAX];
extern int WindowTextSize[WMAX];
extern short GrafWindow[WMAX];
extern short LockedWindow[WMAX];
extern short OKvScroll[WMAX],OKhScroll[WMAX];
extern short OKgrow[WMAX];
extern short Adjustable[WMAX];
extern short NeedSave[WMAX];
extern int Freebottom[WMAX];
extern short Editable[WMAX],IsHTML[WMAX],IsText[WMAX],Weird[WMAX];
extern short HasFields[WMAX];
extern short IsDialog[WMAX];
extern int WindowUsesThemeBkgd[WMAX];
extern int FileTypeIndexToWindowFileIndex[MAXFILETYPEINDEX];
extern short gFileType[WMAX];
extern char **p_FileInfo[WMAX];
// extern Cursor EditCursor,WatchCursor,CrossCursor,HelpCursor,KeyboardCursor,
//	WheelCursor[4],FootCursor[8],DiskCursor[2];
extern int Jwheel,Jfeet,Jdisk;
extern int Jbutt;
// extern ControlHandle Hbutt[MAXBUTT];
extern int CompiledGr,CompiledPt,CompiledAl,CompiledIn,
	CompiledCsObjects,CompiledRegressions,LoadedIn,LoadedGl,CompiledGl,LoadedCsoundInstruments,
	Interactive,NotFoundMetronom,NotFoundNatureTime;
extern int NotBPCase[MAXNOTBPCASES];
extern int Grammar_has_periods;
extern int Hmin[WMAX],Hmax[WMAX],Hzero[WMAX],Vmin[WMAX],Vmax[WMAX],Vzero[WMAX];
extern int Created[WMAX];
extern char FileName[WMAX][MAXNAME+1],CsFileName[MAXNAME+1],MIDIfileName[MAXNAME+1],
	CsoundOrchestraName[MAXNAME+1];
extern int MinPeriod;
// extern FSSpec MIDIfileSpec;
extern float EndFadeOut,AdvanceTime;
extern double CsScoreEnd;
extern int CsoundRT, CsoundRTport, CsoundRTMidiDelay;
extern int SuperColliderRT, SuperColliderResource, OSCRT;
extern volatile int MIDIQuitRequested, PlayAgainRequested, MuteNotesOff;
extern int InteractionIgnored;
extern char InteractionfileName[500];
extern int OSCCsoundPort, OSCCsoundAdvance;
extern char* OSCCsoundInstruments;
extern int ObjectCsPitchFormat[MAXINSTRUMENTS], ObjectCsPitchIndex[MAXINSTRUMENTS];
extern char* CsRTDumpName;
extern char SuperColliderHost[];
extern int CurrentVolume[MAXCHAN+1];
extern char FilePrefix[WMAX][5];
extern char FileOldPrefix[WMAX][5];
extern char FileExtension[WMAX][6];
extern char FileOldExtension[WMAX][6];
extern char DocumentTypeName[WMAX][21];
extern char DeftName[WMAX][MAXNAME];
extern char WindowName[WMAX][MAXNAME];
extern char OutFileName[MAXLIN];
extern long WindowParID[WMAX],ParIDstartup,ParIDbp2;
// extern Str255 DeftVolName;
extern short TheVRefNum[WMAX],RefNumStartUp,RefNumbp2;

extern int Nature_of_time,UseBufferLimit,NeedAlphabet,CompleteDecisions,OkWait;
extern int PrototypeTickChannel,PrototypeTickKey,PrototypeTickVelocity;
extern int TickChannel[MAXTICKS],TickKey[MAXTICKS],TickVelocity[MAXTICKS],MuteTick[MAXTICKS],
	TickDuration[MAXTICKS],
	TickCycle[MAXTICKS],TickPosition[MAXTICKS],iTick,jTick,UseBullet,NeedZouleb;
extern long ThisTick[MAXTICKS][MAXBEATS];
extern int InitOn,SetTimeOn,ComputeOn,PolyOn,CompileOn,SoundOn,SelectOn,PrintOn,InputOn,
	ClickRuleOn,GraphicOn,ReadKeyBoardOn,ButtonOn,PauseOn,AlertOn,PlaySelectionOn,PlayChunks,Create_set,LastChunk,PlayAllChunks,
	PlayPrototypeOn,MIDIfileOn,EventListOn,WaitOn,ExpandOn,ReceivedOpenAppEvent,Oms,GotAlert,NewOrchestra,ChangedMIDIprogram,
	AEventOn,LoadOn,SaveOn,SelectPictureOn,EnterOn,Option,EmptyBeat,TickDone,
	FoundNote,NoCursor,ItemOutPutOn,ItemCapture,TickCapture,TickCaptureStarted,AskedAboutCsound;

extern int HideMessages;
extern double MaxTempo,InvMaxTempo,TokenLimit,InvTokenLimit;
extern double MaxFrac;
extern int HaveAppearanceManager;
extern int RunningOnOSX;
extern int WaitForSpace, WaitForEver;
extern short MPEnote[17], MPEold_note[17], MPEnew_note[17], MPEscale[17];
extern int MPEpitch[17];
extern long MPEreleased[17], MPEreleaseCount;
// extern ControlActionUPP vScrollUPP,hScrollUPP;
// extern NSWReply** MIDIfileReply;
// extern NSWReply** CsFileReply;
// extern FSSpec TempSpec;
// extern UInt32 NumInstalledDrivers;
// extern BPMidiDriver** InstalledDrivers;
// extern DynamicMenuItem** InstalledMenuItems;
extern long WidthMax,HeightMax;

extern int check_memory_use;
extern Handle mem_ptr[5000];
extern int i_ptr, hist_mem_ptr[5000], size_mem_ptr[5000];

extern char OutputDir[MAXLIN];
extern FILE * imagePtr;
extern FILE * outPtr;
extern FILE * weightPtr;
extern int N_image;
extern long MaxConsoleTime;
extern int NumberScales, MaxScales, DefaultScaleParam, ToldAboutScale;
extern char LastSeen_scale[100];
extern t_scale** Scale;
extern char Exported_scale[100],Exported_instrument[MAXINSTRUMENTS];
extern int trace_scale, trace_capture;

extern int WarnedBlockKey,WarnedRangeKey;

extern size_t MaxMIDIMessages;
extern MIDI_Event* eventStack;
extern unsigned long EventOrder,ItemEventOrder;
extern volatile int PerformanceStopped;
extern long eventCount, eventCountMax;
extern UInt64 initTime;
extern long ExpectedEndTime,ChunkEndTime;
extern UInt64 FirstEventTime;
extern int FirstNoteOn;
extern int ToldPitchbend, ToldStop;

extern int stop(int,char*);
extern int MIDIflush(int,int);

extern char PathToMidiFile[MAXLIN];
extern int SetMidiFileNr;
extern int WeightsFileExists;

extern BPConsoleOpts gOptions;

#endif // BP3_DECL_H
