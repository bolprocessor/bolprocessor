// ConsoleStubs.c (BP3)
// August 11, 2013

/*  This file is a part of Bol Processor
This project was initiated by Bernard Bel in 1981 and further implemented
with the help of Jim Kippen, Srikumar K. Subramanian and Anthony Kozar.
Copyright (c) 1981-2026 by Bernard Bel and contributors
Copyright (c) 2013, 2020 by Anthony Kozar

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

#include <string.h>

#include "-BP3.h"
#include "-BP3decl.h"
// Comments "// note N (real-time Csound)" in this file refer to the numbered notes of the technical description of real-time Csound: https://bolprocessor.org/tech-analysis-of-real-time-csound/
// #include "ConsoleGlobals.h"
// #include "ConsoleMessages.h"

// Stubs to replace missing functions from BP3 Carbon GUI and from Mac OS X Carbon libraries

/* These are BP3 functions -- some of these may end up utilizing callbacks
   set by host application using the client API ... */

int PleaseWait(void) {
	return(OK);
	}

int StopWait(void) {
	return(OK);
	}

void SetDefaultCursor(void) {
	return;
	}

int BPActivateWindow(int mode,int newNw) {
	BP_NOT_USED(mode);
	BP_NOT_USED(newNw);
	return OK;
	}

int AppendScript(int command) {	// OBSOLETE
	BP_NOT_USED(command);
	return OK;
	}


int EndScript(void) {
	if(ScriptExecOn > 0) ScriptExecOn--;
	return OK;
	}

/*
int StartCount(void)
{
	return OK;
}

 int StopCount(int i)
{
	BP_NOT_USED(i);
	return OK;
} */

int CheckLoadedPrototypes(void) {
	if(NeedAlphabet && !ObjectMode && !ObjectTry && (rtMIDI || OutCsound || WriteMIDIfile)) {
		ObjectTry = TRUE;
	/*	BPPrintMessage(0,odWarning, "Loading object prototypes is not yet possible in the "
			"console version, so MIDI and Csound output may not work correctly.\n");
		return MISSED; */
		}
	return OK; // ??
	}

int LoadAlphabet(int w) {

	// If an alphabet was loaded due to a command-line argument, or none is referenced
	// in "window" w, the data file, or the grammar file, then everything's fine.
	if(LoadedAlphabet) return OK;
	if(w == -1 && GetAlphaName(wData) != OK && GetAlphaName(wGrammar) != OK)
		return OK;
	else if(GetAlphaName(w) != OK) return OK;
	
	// Otherwise, if a -al reference was found somewhere, we should load it.
	// FIXME: for now, we just warn the user!
	BPPrintMessage(0,odWarning, "Ignoring alphabet file specified in data or grammar file!\n");
	BPPrintMessage(0,odWarning, "(You can specify an alphabet file as a command-line argument).\n");
	return MISSED;
	}

int ShowSelect(int dir,int w) {
	BP_NOT_USED(dir);
	BP_NOT_USED(w);
	return OK;
	}

/* int Reformat(int w,int font,int size,int face,RGBColor* p_color,int manual,int force)
{
	BP_NOT_USED(w);
	BP_NOT_USED(font);
	BP_NOT_USED(size);
	BP_NOT_USED(face);
	BP_NOT_USED(p_color);
	BP_NOT_USED(manual);
	BP_NOT_USED(force);
	return OK;
} */

int InterruptCompute(int igram,t_gram *p_gram,int repeat,int grtype,int mode) {
	BP_NOT_USED(igram);
	BP_NOT_USED(p_gram);
	BP_NOT_USED(repeat);
	BP_NOT_USED(grtype);
	BP_NOT_USED(mode);
	
/*	if(StepProduce || StepGrammars) {
		BPPrintMessage(0,odWarning, "Step-by-step production and step subgrammars options "
			"do not work yet in the console version.\n");
	} */
	BPPrintMessage(0,odWarning, "Continuing from InterruptCompute()...\n");
	return OK;
	}

static int MakeCsoundScoreFile(OutFileInfo* finfo);

/* Console version of PrepareCsFile() just assumes that score file name
   has been set by a command-line argument */
int PrepareCsFile(void) {
	if(!CsScoreOpened)	{
		// note 3 (real-time Csound)
		// With real-time Csound (CsoundRT), the score may have no file: its lines are only sent to Csound
		if(gOptions.outputFiles[ofiCsScore].name != NULL || CsoundRT) {
			return MakeCsoundScoreFile(&(gOptions.outputFiles[ofiCsScore]));
			}
		}

	return OK;
	}

/* Renamed this function from "MakeCsFile" so that the parameter could be changed
   without clashing with Carbon GUI version.  I'm not sure that it makes any more
   sense to pass the whole OutFileInfo than just the pathname though since 
   CloseCsScore() takes no parameter. */
static int MakeCsoundScoreFile(OutFileInfo* finfo) {
	FILE *fout;
	int i, i_table;
	
	// note 3 (real-time Csound)
	if(finfo->name == NULL) fout = NULL; // Real-time Csound without a score file
	else if(strcmp(finfo->name, "-") == 0)	{
		// if name is "-", use stdout and don't "open" finfo
		fout = stdout;
		}
	else {
		// open the file for writing
		ShowMessage(TRUE,wMessage,"\nCreating new Csound score file...");
		fout = OpenOutputFile(finfo, "w");
		if(!fout) {
			BPPrintMessage(0,odError, "\n=> Could not open file for score %s\n", finfo->name);
			return MISSED;
			}
		}
	
	// set up Csound score output
	SetOutputDestinations(odCsScore, fout);
	ResetOutputSize(odCsScore); // 2026-11-13
	CsRefNum = odCsScore;
	CsScoreOpened = YES;
	CsScoreEnd = 0.;
	if(WriteToFile(NO,CsoundFileFormat,"; Csound score",CsRefNum) != OK) {
		ShowMessage(TRUE,wMessage,"Can't write to Csound score file. Unknown error 1");
		CloseCsScore();
		return(ABORT);
		}
	i_table = 0;
	for(i = 0; i < MaxCsoundTables; i++) {
		if((*p_CsoundTables)[i] !=  NULL) {
			i_table++;
			if(trace_scale) BPPrintMessage(0,odInfo, "Writing: %s\n",(*(*p_CsoundTables)[i]));
			WriteToFile(NO,CsoundFileFormat,(*(*p_CsoundTables)[i]),CsRefNum);
			}
		}
	if(i_table == 0)
		WriteToFile(NO,CsoundFileFormat,"f1 0 32768 10 1 ; This table can be changed\n",CsRefNum);
	else
		WriteToFile(NO,CsoundFileFormat,"",CsRefNum);
	return OK;
	}


int CloseCsScore(void) {
	char line[MAXLIN];
	
	if(!CsScoreOpened) return(OK);
	// The "e" line will automatically be deleted if this score belongs to a sound-object prototype — see function fix_csound_score() in prototype.php
#if CSOUND_SECTIONS
	// After the final "s", "e" adds an empty section of EndFadeOut seconds
	if(EndFadeOut > 0.) {
		my_sprintf(line,"e %.3f",EndFadeOut);
		}
	else strcpy(line,"e");
#else
	// Single section: "e" gives the end of the score, EndFadeOut seconds after the end of the last note
	if(CsScoreEnd + EndFadeOut > 0.) {
		my_sprintf(line,"e %.3f",CsScoreEnd + EndFadeOut);
		}
	else strcpy(line,"e");
#endif
	// 'e' terminates a Csound score
	if(!ConvertMIDItoCsound) WriteToFile(NO,CsoundFileFormat,line,CsRefNum);
	Date(line);
	my_sprintf(Message,"\n; this score was created by the Bol Processor console on %s",line);
	WriteToFile(NO,CsoundFileFormat,Message,CsRefNum);
	SetOutputDestinations(odCsScore, NULL);
	CsScoreOpened = FALSE;
	if(gOptions.outputFiles[ofiCsScore].name != NULL) {
		CloseOutputFile(&(gOptions.outputFiles[ofiCsScore]));
		BPPrintMessage(0,odInfo, "Closing the Csound score file %s\n", gOptions.outputFiles[ofiCsScore].name);
		}
	// note 13 (real-time Csound)
	if(CsoundRT) return CsRTEnd(); // Send the remaining lines and wait for the end of the performance

	return OK;
	}

int CheckTextSize(int w) {
	BP_NOT_USED(w);
	return OK;
	}


/* These are Mac OS X Carbon calls that could have useful replacements in
   the console/library build or that are too numerous in the BP3 source code
   to conditionalize with the preprocessor. */

void SysBeep(short duration) {
	BP_NOT_USED(duration);
	// FIXME: should probably only send \007 to a terminal ?
	BPPrintMessage(0,odWarning, "\007Beep!\n");
	return;
	}

/*
int Button(void)
{
	// See docs-developer/Uses-of-Button.txt for a discussion of this function
	// and why this return value may not be OK in the future! 
	return FALSE;
} */
