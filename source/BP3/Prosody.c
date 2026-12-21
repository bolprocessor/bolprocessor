// Prosody.c (BP3)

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

/* 2026-12-20 Prosody of spoken sound-objects (bols) - by Claude

 _tala(SIGNS, MATRA) declares the tala of the item, e.g. _tala(x.4 2.4 0.4 3.4, 1/4) for tintal:
 - SIGNS are its vibhags (divisions), each a clap sign followed by its number of matras (beats of the tala):
   x = sam, 0 = khali (wave), 1 to 9 = tali (clap); the sign and the number are separated by '.' (optional after x or o),
   e.g. "x.4 2.4 0.4 3.4" (tintal), "x.3 0.3" (dadra), "0.3 1.2 2.2" (rupak, whose sam is khali).
 - MATRA is the duration of a matra in beats of the metronome: an integer, a ratio p/q or a decimal number (1 by default).
 Sam is the start of the item, so the cycle starts there.

 The sound-objects whose prototype is "Spoken" (key "Spoken" of the -so file) get an accent and an intonation computed
 from the tala and from their phrase, when an item containing _tala() is played. A phrase is a run of spoken objects of
 the same sequence (field) of the item, ending at a silence or at an object landing on sam.
 - Accents (volume, in dB): sam, tali, khali and other matras (on the beat), softer bols in a khali vibhag.
 - Intonation (pitchbend, in cents): each phrase falls from PROSODY_HIGH to PROSODY_LOW (declination); accented bols are higher;
   the last bol of a phrase of 3 or more falls by PROSODY_CADENCE.
 They are applied by CscoreWrite() to the lines of the Csound scores of these objects: volume fields multiplied, pitchbend
 fields moved (the instrument needs a pitchbend argument and a pitchbend range). So they reach Csound score files,
 real-time Csound and real-time SuperCollider (arguments vol and bend). */

#ifndef _H_BP3
#include "-BP3.h"
#endif

#include "-BP3decl.h"

// Accents in dB, on the beat (matra)
#define PROSODY_SAM_DB 6.
#define PROSODY_TALI_DB 4.
#define PROSODY_KHALI_DB 1.5
#define PROSODY_MATRA_DB 2.
#define PROSODY_INKHALI_DB -2.	// Every bol of a khali vibhag, except on sam
// Intonation in cents
#define PROSODY_HIGH 120.		// Start of a phrase
#define PROSODY_LOW -80.		// End of a phrase
#define PROSODY_ACCENT_CENTS 60.	// Bol on a matra
#define PROSODY_SAM_CENTS 120.	// Bol on sam
#define PROSODY_CADENCE 350.	// Fall of the last bol of a phrase
#define PROSODY_GAP 20			// A silence longer than this (ms) ends a phrase
#define PROSODY_ONBEAT 0.05		// Tolerance (fraction of a matra) for a bol on the beat

typedef struct {
	char text[MAXLIN / 2];
	int nvibhag;
	int matras[MAXVIBHAG];
	int clap[MAXVIBHAG];	// -1 = sam (x), 0 = khali, n = tali
	int totalmatras;
	double matrabeats;
	} TalaDef;

static TalaDef Tala[MAXTALA];
static int NumberTalas = 0;
static int CurrentTala = -1;
static long ProsodyMax = 0;
static char *ProsodyHas = NULL;
static double *ProsodyVol = NULL, *ProsodyCents1 = NULL, *ProsodyCents2 = NULL;
static Milliseconds ProsodyOrigin = 0;
static int ProsodyWarnedNoBend = FALSE;

static int TalaError(char *line,char *why) {
	my_sprintf(Message,"\nIncorrect argument in '_tala(%s)': %s. Example: _tala(x.4 2.4 0.4 3.4, 1/4) for tintal with a matra of 1/4 beat\n",line,why);
	Print(wTrace,Message);
	return(ABORT);
	}

int FindTala(char *line) {
	// Returns the index of the definition of _tala(line), creating it if needed, or ABORT
	TalaDef t;
	char *p,c;
	int i,n,sign;
	double num,den;

	p = line;
	t.nvibhag = t.totalmatras = 0;
	t.matrabeats = 1.;
	while(TRUE) {
		while(MySpace(*p)) p++;
		c = *p;
		if(c == '\0' || c == ',') break;
		if(t.nvibhag >= MAXVIBHAG) return(TalaError(line,"too many vibhags"));
		if(c == 'x' || c == 'X') {
			sign = -1; p++;
			if((*p) == '.') p++;
			}
		else if(c == 'o' || c == 'O') {
			sign = 0; p++;
			if((*p) == '.') p++;
			}
		else if(isdigit(c)) {
			sign = c - '0'; p++;
			if((*p) != '.') return(TalaError(line,"a clap sign 0 to 9 must be followed by '.' and its number of matras, e.g. 2.4"));
			p++;
			}
		else return(TalaError(line,"each vibhag starts with x (sam), 0 (khali) or a tali number"));
		if(!isdigit(*p)) return(TalaError(line,"missing number of matras after a clap sign"));
		for(n=0; isdigit(*p); p++) {
			n = 10 * n + (*p) - '0';
			if(n > 1000) return(TalaError(line,"too many matras"));
			}
		if(n < 1) return(TalaError(line,"a vibhag needs at least one matra"));
		if((*p) != '\0' && (*p) != ',' && !MySpace(*p)) return(TalaError(line,"vibhags must be separated by spaces"));
		t.matras[t.nvibhag] = n;
		t.clap[t.nvibhag] = sign;
		t.nvibhag++;
		t.totalmatras += n;
		}
	if(t.nvibhag == 0) return(TalaError(line,"no vibhag"));
	if((*p) == ',') {
		p++;
		while(MySpace(*p)) p++;
		if(!isdigit(*p)) return(TalaError(line,"the duration of a matra (in beats) is expected after ','"));
		num = strtod(p,&p);
		den = 1.;
		while(MySpace(*p)) p++;
		if((*p) == '/') {
			p++;
			while(MySpace(*p)) p++;
			if(!isdigit(*p)) return(TalaError(line,"incorrect ratio"));
			den = strtod(p,&p);
			}
		while(MySpace(*p)) p++;
		if((*p) != '\0') return(TalaError(line,"unexpected text after the duration of a matra"));
		if(num <= 0. || den <= 0.) return(TalaError(line,"the duration of a matra must be positive"));
		t.matrabeats = num / den;
		}
	// Text as written (spaces reduced), for display and to find an identical definition
	for(i=0, p=line; (*p) != '\0' && i < (int)sizeof(t.text) - 1; p++) {
		if(MySpace(*p)) {
			if(i > 0 && t.text[i-1] != ' ' && t.text[i-1] != ',') t.text[i++] = ' ';
			continue;
			}
		if((*p) == ',' && i > 0 && t.text[i-1] == ' ') i--;
		t.text[i++] = (*p);
		if((*p) == ',') t.text[i++] = ' ';
		}
	while(i > 0 && t.text[i-1] == ' ') i--;
	t.text[i] = '\0';
	for(i=0; i < NumberTalas; i++)
		if(strcmp(Tala[i].text,t.text) == 0) return(i);
	if(NumberTalas >= MAXTALA) {
		Print(wTrace,"\nToo many different '_tala()' definitions");
		return(ABORT);
		}
	Tala[NumberTalas] = t;
	return(NumberTalas++);
	}

char* TalaText(int n) {
	if(n < 0 || n >= NumberTalas) return("?");
	return(Tala[n].text);
	}

void ProsodyItemTala(tokenbyte **p_a) {
	// Called by PlayBuffer1(): the tala of the item is that of its first _tala()
	long i;
	tokenbyte m,p;

	CurrentTala = -1;
	if(p_a == NULL) return;
	for(i=0; ; i+=2) {
		m = (*p_a)[i]; p = (*p_a)[i+1];
		if(m == TEND && p == TEND) break;
		if(m == T12 && p >= TALATOKEN && p < TALATOKEN + NumberTalas) {
			CurrentTala = p - TALATOKEN;
			return;
			}
		}
	}

static long *SortList = NULL;

static int CompareInstances(const void *a,const void *b) {
	long ka = *(const long*)a, kb = *(const long*)b;
	if((*p_Instance)[ka].nseq != (*p_Instance)[kb].nseq)
		return((*p_Instance)[ka].nseq < (*p_Instance)[kb].nseq ? -1 : 1);
	if((*p_Instance)[ka].starttime != (*p_Instance)[kb].starttime)
		return((*p_Instance)[ka].starttime < (*p_Instance)[kb].starttime ? -1 : 1);
	return(ka < kb ? -1 : (ka > kb));
	}

static void BeatPosition(TalaDef *t,double matra_ms,Milliseconds date,int *p_onbeat,int *p_cycle,int *p_vibhag,int *p_vibstart) {
	// Position of 'date' (ms from the start of the item) in the cycle of the tala
	double pos;
	long m;
	int c,v,sum;

	pos = (double) date / matra_ms;
	m = (long) floor(pos + 0.5);
	*p_onbeat = (fabs(pos - (double) m) < PROSODY_ONBEAT);
	if(!(*p_onbeat)) m = (long) floor(pos);
	c = (int) (m % t->totalmatras);
	if(c < 0) c += t->totalmatras;
	*p_cycle = c;
	for(v=0, sum=0; v < t->nvibhag; v++) {
		if(c < sum + t->matras[v]) break;
		sum += t->matras[v];
		}
	if(v >= t->nvibhag) v = t->nvibhag - 1;
	*p_vibhag = v;
	*p_vibstart = (c == sum);
	}

int ProsodyCompute(long kmax,Milliseconds origin) {
	// Called by MakeSound() before writing the item: accents and intonation of each spoken object instance
	TalaDef *t;
	long k,n,nlist,first,last,ik;
	int j,onbeat,cycle,vibhag,vibstart,nseq;
	double matra_ms,beat_ms,db,accent,PhStart,PhEnd,b1,b2;
	Milliseconds start,end,prevend;

	ProsodyOrigin = origin;
	if(ProsodyHas != NULL) {
		for(k=0; k <= ProsodyMax; k++) ProsodyHas[k] = FALSE;
		}
	if(CurrentTala < 0 || p_Spoken == NULL || p_Instance == NULL || kmax < 2) return(OK);
	t = &Tala[CurrentTala];
	beat_ms = (Pclock > 0 && Qclock > 0) ? (1000. * Pclock / Qclock) : 1000.;
	matra_ms = beat_ms * t->matrabeats;
	if(matra_ms < 1.) return(OK);

	if(kmax > ProsodyMax || ProsodyHas == NULL) {
		free(ProsodyHas); free(ProsodyVol); free(ProsodyCents1); free(ProsodyCents2); free(SortList);
		ProsodyHas = (char*) calloc(kmax + 1,sizeof(char));
		ProsodyVol = (double*) calloc(kmax + 1,sizeof(double));
		ProsodyCents1 = (double*) calloc(kmax + 1,sizeof(double));
		ProsodyCents2 = (double*) calloc(kmax + 1,sizeof(double));
		SortList = (long*) calloc(kmax + 1,sizeof(long));
		if(ProsodyHas == NULL || ProsodyVol == NULL || ProsodyCents1 == NULL || ProsodyCents2 == NULL || SortList == NULL) {
			free(ProsodyHas); free(ProsodyVol); free(ProsodyCents1); free(ProsodyCents2); free(SortList);
			ProsodyHas = NULL; ProsodyVol = ProsodyCents1 = ProsodyCents2 = NULL; SortList = NULL;
			ProsodyMax = 0;
			BPPrintMessage(0,odError,"=> Not enough memory for the prosody of spoken objects\n");
			return(OK);
			}
		ProsodyMax = kmax;
		}

	for(k=2, nlist=0; k <= kmax; k++) {
		j = (*p_Instance)[k].object;
		if(j < 0) j = -j;
		if(j < 2 || j >= Jbol || !(*p_Spoken)[j]) continue;
		SortList[nlist++] = k;
		}
	if(nlist == 0) return(OK);
	qsort(SortList,(size_t) nlist,sizeof(long),CompareInstances);

	// Phrases: consecutive spoken objects of the same sequence, ending at a silence or at sam
	first = 0;
	while(first < nlist) {
		nseq = (*p_Instance)[SortList[first]].nseq;
		prevend = (*p_Instance)[SortList[first]].endtime;
		for(last = first; last + 1 < nlist; last++) {
			ik = SortList[last + 1];
			if((*p_Instance)[ik].nseq != nseq) break;
			if((*p_Instance)[ik].starttime - prevend > PROSODY_GAP) break;
			if(last > first) {	// The object of 'last' lands on sam: it ends the phrase
				BeatPosition(t,matra_ms,(*p_Instance)[SortList[last]].starttime,&onbeat,&cycle,&vibhag,&vibstart);
				if(onbeat && cycle == 0) break;
				}
			prevend = (*p_Instance)[ik].endtime;
			}
		PhStart = (double) (*p_Instance)[SortList[first]].starttime;
		PhEnd = (double) (*p_Instance)[SortList[last]].endtime;
		if(PhEnd <= PhStart) PhEnd = PhStart + 1.;
		for(n = first; n <= last; n++) {
			k = SortList[n];
			start = (*p_Instance)[k].starttime;
			end = (*p_Instance)[k].endtime;
			BeatPosition(t,matra_ms,start,&onbeat,&cycle,&vibhag,&vibstart);
			db = 0.; accent = 0.;
			if(onbeat) {
				if(cycle == 0) {
					db = PROSODY_SAM_DB; accent = PROSODY_SAM_CENTS;
					}
				else if(vibstart) {
					db = (t->clap[vibhag] == 0) ? PROSODY_KHALI_DB : PROSODY_TALI_DB;
					accent = PROSODY_ACCENT_CENTS;
					}
				else {
					db = PROSODY_MATRA_DB; accent = PROSODY_ACCENT_CENTS;
					}
				}
			if(t->clap[vibhag] == 0 && !(onbeat && cycle == 0)) db += PROSODY_INKHALI_DB;
			ProsodyVol[k] = pow(10.,db / 20.);
			if(last > first) {
				b1 = PROSODY_HIGH + (PROSODY_LOW - PROSODY_HIGH) * ((double) start - PhStart) / (PhEnd - PhStart);
				b2 = PROSODY_HIGH + (PROSODY_LOW - PROSODY_HIGH) * ((double) end - PhStart) / (PhEnd - PhStart);
				}
			else b1 = b2 = 0.;
			ProsodyCents1[k] = b1 + accent;
			ProsodyCents2[k] = b2 + accent;
			if(n == last && last - first >= 2) ProsodyCents2[k] = ProsodyCents1[k] - PROSODY_CADENCE;
			ProsodyHas[k] = TRUE;
			}
		first = last + 1;
		}
	return(OK);
	}

int ProsodyLine(int k,Milliseconds time_ms,double dur_ms,double *p_cents1,double *p_cents2,double *p_vol) {
	// Called by CscoreWrite() for a line of the Csound score of instance k starting at time_ms (absolute) and lasting dur_ms.
	// Returns TRUE if the line gets prosody
	double s,e,f1,f2;
	Milliseconds rel;

	if(ProsodyHas == NULL || k < 0 || k > ProsodyMax || !ProsodyHas[k]) return(FALSE);
	s = (double) (*p_Instance)[k].starttime;
	e = (double) (*p_Instance)[k].endtime;
	rel = time_ms - ProsodyOrigin;
	if(e > s) {
		f1 = ((double) rel - s) / (e - s);
		f2 = ((double) rel + dur_ms - s) / (e - s);
		}
	else f1 = f2 = 0.;
	if(f1 < 0.) f1 = 0.; if(f1 > 1.) f1 = 1.;
	if(f2 < 0.) f2 = 0.; if(f2 > 1.) f2 = 1.;
	*p_cents1 = ProsodyCents1[k] + f1 * (ProsodyCents2[k] - ProsodyCents1[k]);
	*p_cents2 = ProsodyCents1[k] + f2 * (ProsodyCents2[k] - ProsodyCents1[k]);
	*p_vol = ProsodyVol[k];
	return(TRUE);
	}

int ProsodyNoBend(void) {
	// Warns once that an instrument playing spoken objects has no pitchbend argument or range
	if(ProsodyWarnedNoBend) return(OK);
	ProsodyWarnedNoBend = TRUE;
	BPPrintMessage(0,odWarning,"👉 Prosody of spoken objects: the Csound instrument has no pitchbend argument or no pitchbend range, so the intonation is not applied (accents are)\n");
	return(OK);
	}
