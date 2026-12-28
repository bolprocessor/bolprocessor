// Tonality.c (BP3) 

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

#ifndef _H_BP3
#include "-BP3.h"
#endif

#include "-BP3decl.h"

int trace_each_scale = 0;

// note 13
int ExportScale(int i_scale) {
	OutFileInfo* finfo;
	const char *path;
	int result;
	char label[256];
	snprintf(label,sizeof label,"%s",*((*Scale)[i_scale].label));
	char scale_path[1024];
	snprintf(scale_path,sizeof scale_path,"%s%s.scl",OutputDir,label);
	int n = snprintf(scale_path, sizeof scale_path,"%s%s.scl",OutputDir,label);
	if(n < 0 || (size_t)n >= sizeof scale_path) {
		BPPrintMessage(0,odError,"=> Scale file path is too long\n");
		return(MISSED);
		}
	result = ExportSCL(i_scale,scale_path,label);
	snprintf(scale_path,sizeof scale_path,"%s%s.kbm",OutputDir,label);
	result = ExportKBM(i_scale,scale_path,label);
	return(OK);
	}

int ExportSCL(int i_scale,char* scale_path,char* label) {
	FILE *fout ;
	fout = my_fopen(1,scale_path,"wb");
	int i_note,keyclass,numgrades;
	double ratio;
	if(!fout) {
		BPPrintMessage(0,odError,"=> Could not create SCL export file %s\n",scale_path);
		return MISSED;
		}
	fprintf(fout,"! %s\n",label);
	fprintf(fout,"! Scala file, ref. https://www.huygens-fokker.org/scala/scl_format.html\n");
	fprintf(fout,"! Exported by the Bol Processor\n");
	numgrades = (*Scale)[i_scale].numgrades;
	fprintf(fout,"%d\n",numgrades);
	// 2026-11-19 Names are stored by grade, whereas 'keyclass' is indexed by named note, so names were shifted and then repeated the first one. Unnamed grades ('•') are written without a name, and the name of the first note (1/1, implicit in SCALA files) is given in a comment, as in the PHP export - fixed by Claude
	char **name0 = (*(*Scale)[i_scale].notenames)[0];
	if(name0 != NULL && strcmp(*name0,"•") != 0) fprintf(fout,"! 1/1 %s\n",*name0);
	for(i_note = 1; i_note <= numgrades; i_note++) {
		ratio = (*(*Scale)[i_scale].tuningratio)[i_note];	
		int cents = (int)lround(1200.0 * log2(ratio));
		if(cents == 1200) fprintf(fout,"2/1");
		else fprintf(fout,"%d cents",cents);
		char **this_name = (*(*Scale)[i_scale].notenames)[i_note];
		if(this_name != NULL && strcmp(*this_name,"•") != 0) fprintf(fout," %s",*this_name);
		fprintf(fout,"\n");
		}
	my_fclose(fout);
	return(OK);
	}

int ExportKBM(int i_scale,char* scale_path,char* label) {
	FILE *fout ;
	fout = my_fopen(1,scale_path,"wb");
	int i_note,keyclass,numgrades;
	double ratio;
	if(!fout) {
		BPPrintMessage(0,odError,"=> Could not create KBM export file %s\n",scale_path);
		return MISSED;
		}
	fprintf(fout,"! %s\n",label);
	fprintf(fout,"! Keyboard mapping (KBM) file\n");
	fprintf(fout,"! Exported by the Bol Processor\n");
	fprintf(fout,"! Size of map. The pattern repeats every so many keys:\n");
	numgrades = (*Scale)[i_scale].numgrades;
	// 2026-11-19 As in PrintThisNote(), consecutive keys play consecutive grades in a scale of up to 12 grades, and consecutive named grades otherwise, so that the pattern repeats every 'numnotes' keys. Before, 'keyclass' was read beyond the named notes - fixed by Claude
	// 2026-12-28 Up to 12 grades: the key numbers of the scale, 'x' for a key it doesn't use (see ScaleKeyClass()) - fixed by Claude
	int octave, period = (*Scale)[i_scale].keyperiod;
	fprintf(fout,"%d\n",period);
	fprintf(fout,"! First MIDI note number to retune:\n0\n");
	fprintf(fout,"! Last MIDI note number to retune:\n127\n");
	fprintf(fout,"! Middle note where the first entry in the mapping is mapped to:\n%d\n",(*Scale)[i_scale].basekey);
	fprintf(fout,"! Reference note for which frequency is given:\n%d\n",(*Scale)[i_scale].basekey);
	fprintf(fout,"! Frequency to tune the above note to (floating point e.g. 440.0):\n%.3f\n",(*Scale)[i_scale].basefreq);
	fprintf(fout,"! Scale degree to consider as formal octave:\n%d\n",numgrades);
	fprintf(fout,"! Mapping\n");
	for(i_note = 0; i_note < period; i_note++) {
		keyclass = ScaleKeyClass(i_scale,(*Scale)[i_scale].basekey + i_note,&octave);
		if(keyclass < 0) fprintf(fout,"x");
		else fprintf(fout,"%d",keyclass);
		fprintf(fout,"\n");
		}
	my_fclose(fout);
	return(OK);
	}

// 2026-12-28 Keys of the grades of a scale. The key numbers of the resource were read and never used: in a scale of up to 12 grades, consecutive keys
// played consecutive grades. In "todi_aak_2" (sa rek gak ma# pa dhak ni, keys 0 1 3 6 7 8 11), 'ga2' found in the note convention gave 'rek1' without any message,
// and 'dhak3' written before the scale was declared gave 'ma#3'. Now a grade is played by its key number, so that a name has the same key in the scale
// and in the note convention, and a note missing from the scale is an error (see CheckNotesInScales()) - fixed by Claude

static int ConventionKeys(int i_scale) {
	// If all notes of the scale are named in the same note convention, in rising order, copy their keys to 'keys', the first one being the base key - by Claude
	int convention,i,pitchclass,first,key,previous,numgrades;
	char *name,*note,*altnote;

	numgrades = (*Scale)[i_scale].numgrades;
	for(convention = ENGLISH; convention <= INDIAN; convention++) {
		first = previous = -1;
		for(i = 0; i < numgrades; i++) {
			if((*((*Scale)[i_scale].notenames))[i] == NULL) return(FALSE);
			name = *((*((*Scale)[i_scale].notenames))[i]);
			for(pitchclass = 0; pitchclass < 12; pitchclass++) {
				switch(convention) {
					case ENGLISH: note = Englishnote[pitchclass]; altnote = AltEnglishnote[pitchclass]; break;
					case FRENCH: note = Frenchnote[pitchclass]; altnote = AltFrenchnote[pitchclass]; break;
					default: note = Indiannote[pitchclass]; altnote = AltIndiannote[pitchclass]; break;
					}
				if(strcmp(name,note) == 0 || strcmp(name,altnote) == 0) break;
				}
			if(pitchclass >= 12) break;
			if(first < 0) first = pitchclass;
			key = modulo(pitchclass - first,12);
			if(key <= previous) break;
			(*((*Scale)[i_scale].keys))[i] = previous = key;
			}
		if(i >= numgrades) {
			(*((*Scale)[i_scale].keys))[numgrades] = 12;
			return(TRUE);
			}
		}
	return(FALSE);
	}

static void SetScaleKeys(int i_scale) {
	// Check the key numbers of the scale and set its period - by Claude
	int i,numgrades,ok;

	numgrades = (*Scale)[i_scale].numgrades;
	if(numgrades > 12) { // Consecutive keys play the named grades
		(*Scale)[i_scale].keyperiod = (*Scale)[i_scale].numnotes;
		return;
		}
	ok = ((*((*Scale)[i_scale].keys))[0] == 0);
	for(i = 1; ok && i <= numgrades; i++) {
		if((*((*Scale)[i_scale].keys))[i] <= (*((*Scale)[i_scale].keys))[i-1]) ok = FALSE;
		}
	if(ok && (*((*Scale)[i_scale].keys))[numgrades] >= MAXKEY) ok = FALSE;
	if(!ok && !ConventionKeys(i_scale)) { // Consecutive keys play consecutive grades
		for(i = 0; i <= numgrades; i++) (*((*Scale)[i_scale].keys))[i] = i;
		}
	(*Scale)[i_scale].keyperiod = (*((*Scale)[i_scale].keys))[numgrades];
	}

int ScaleKeyClass(int i_scale,int key,int *p_octave) {
	// Return the grade of the scale played by 'key', and its octave, or -1 if the scale doesn't use this key - by Claude
	int i,basekey,period,position;

	basekey = (*Scale)[i_scale].basekey;
	period = (*Scale)[i_scale].keyperiod;
	position = modulo(key - basekey,period);
	*p_octave = (*Scale)[i_scale].baseoctave + (int) floor(((double) key - basekey) / period);
	if((*Scale)[i_scale].numgrades > 12) return((*((*Scale)[i_scale].keyclass))[position]);
	for(i = 0; i < (*Scale)[i_scale].numgrades; i++)
		if((*((*Scale)[i_scale].keys))[i] == position) return(i);
	return(-1);
	}

void KeyNotInScale(int i_scale,int key) {
	// Keys of sound-objects or mapped keys, not checked by CheckNotesInScales(): played with their equal-tempered pitch - by Claude
	static int told = 0,lastkey = -1,lastscale = -1;
	char this_key[100];

	if(told >= 5 || (key == lastkey && i_scale == lastscale)) return;
	lastkey = key; lastscale = i_scale; told++;
	PrintThisNote(0,key,0,-1,this_key);
	BPPrintMessage(0,odWarning,"=> Key #%d (« %s ») does not exist in _scale(%s): its equal-tempered pitch is played\n",key,this_key,*((*Scale)[i_scale].label));
	if(told == 5) BPPrintMessage(0,odInfo,"(Maybe more similar cases)\n");
	}

int CheckNotesInScales(long kmax) {
	// Before an item is played, check that its simple notes exist in the scale given by _scale(). Each missing note is reported once. Return MISSED if a note is missing - by Claude
	int i,j,key,i_scale,octave,n,result;
	long k;
	char told[MAXKEY],this_key[100],**ptr;
	int toldscale = 0;

	if(Scale == NULL || NumberScales < 1) return(OK);
	result = OK; n = 0;
	for(k = 2; k <= kmax; k++) {
		j = (*p_Instance)[k].object;
		if(j < 0) j = -j;
		if(j < 16384) continue;
		i_scale = FindScale((*p_Instance)[k].scale);
		if(i_scale < 1 || i_scale > NumberScales) continue;
		if((*Scale)[i_scale].numgrades > 12 || (*Scale)[i_scale].keyperiod <= (*Scale)[i_scale].numgrades) continue; // All keys are used
		if((*p_Instance)[k].mapmode != OFF) continue; // See KeyNotInScale()
		key = GoodKey(j);
		if((*p_Instance)[k].transposefirst) TransposeKey(&key,(*p_Instance)[k].transposition);
		key = ExpandKey(key,(*p_Instance)[k].xpandkey,(*p_Instance)[k].xpandval);
		if(!(*p_Instance)[k].transposefirst) TransposeKey(&key,(*p_Instance)[k].transposition);
		if(key < 0 || key >= MAXKEY) continue; // Reported by TransposeAndExpand()
		if(ScaleKeyClass(i_scale,key,&octave) >= 0) continue;
		result = MISSED;
		if(i_scale != toldscale) {
			for(i = 0; i < MAXKEY; i++) told[i] = FALSE;
			toldscale = i_scale;
			}
		if(told[key]) continue;
		told[key] = TRUE;
		if(++n > 10) continue;
		PrintThisNote(0,key,0,-1,this_key);
		BPPrintMessage(0,odError,"=> Note « %s » does not exist in _scale(%s), whose notes are:",this_key,*((*Scale)[i_scale].label));
		for(i = 0; i < (*Scale)[i_scale].numgrades; i++)
			if((ptr = (*((*Scale)[i_scale].notenames))[i]) != NULL) BPPrintMessage(0,odError," %s",*ptr);
		BPPrintMessage(0,odError,"\n");
		}
	return(result);
	}

// note 1
int CreateMicrotonalScale(char* line, char* name, char* note_names, char* key_numbers, char* fractions, char* baseoctave_string) {
	// "line" contains the scale as defined in Csound GEN51 format
	char c, curr_arg[MAXLIN], label[MAXLIN], this_note[MAXLIN], this_fraction_arg[MAXLIN], note_name[20],key_number_string[20];
	char** ptr;
	int i,i_note,j_note,temp_note,key,this_key,octave,temp_octave,numnotes,note_key_class,keyclass,keyclass_near,j,k,pos,n_args,space,numgrades,baseoctave,basekey,numerator,delta_key,pitchclass,num[100],den[100];
	double blockkey_temp_freq, frequency, temp_pitch, pitch_ratio, interval;
	
	if(strlen(line) == 0 || line[0] != 'f') return(OK);
	n_args = 0;
	for(i = 0; i < MAXLIN; i++) curr_arg[i] = '\0';
	space = FALSE;
	for(pos = 0; pos < strlen(line); pos++) {
		if((c=line[pos]) == ' ') {
			if(!space) n_args++;
			else continue;
			space = TRUE;
			if(n_args == 4) {
				if(abs((int) atol(curr_arg)) != 51) return(EXIT); // This is a different table function
				NumberScales++;
				if((NumberScales + 3) > MAXCONVENTIONS) {
					BPPrintMessage(0,odError,"\n=> Too many scales! Maximum is %d\n",MAXCONVENTIONS);
					return(ABORT);
					}
				if(Scale == NULL) Scale = (t_scale**) GiveSpace((Size)(MaxScales * sizeof(t_scale)));
				else {
					if(NumberScales >= MaxScales) {
						Scale = (t_scale**) IncreaseSpace((Handle)Scale);
						MaxScales = MyGetHandleSize((Handle)Scale) / sizeof(t_scale);
						}
					}
				}
			if(n_args == 5) {
			//	BPPrintMessage(0,odInfo,"Scale %d (%s), n_args = %d\n",NumberScales,name,n_args);
				(*Scale)[NumberScales].deviation = (short**) GiveSpace((Size)(MAXKEY * sizeof(short)));
				(*Scale)[NumberScales].blockkey_shift = (short**) GiveSpace((Size)(MAXKEY * sizeof(short)));
				}
			switch(n_args) {
				case 5:
					(*Scale)[NumberScales].numgrades = numgrades = (int) atol(curr_arg); // Don't use atoi() because integers are 4 bytes
				//	BPPrintMessage(0,odError,"numgrades = %d\n",numgrades);
					(*Scale)[NumberScales].tuningratio = (double**) GiveSpace((Size)((numgrades + 1) * sizeof(double)));
					(*Scale)[NumberScales].notenames = (char****) GiveSpace((Size)((numgrades + 1) * sizeof(char**)));
					for(i = 0; i <= numgrades; i++) (*((*Scale)[NumberScales].notenames))[i] = NULL; // 2026-11-19 GiveSpace() doesn't clear memory, and ExportSCL() checks missing names
					(*Scale)[NumberScales].keys = (int**) GiveSpace((Size)((numgrades + 1) * sizeof(int)));
					(*Scale)[NumberScales].keyclass = (int**) GiveSpace((Size)((numgrades + 1) * sizeof(int)));
					for(i = 0; i <= numgrades; i++) (*((*Scale)[NumberScales].keys))[i] = -1; // 2026-12-28 Missing key numbers, see SetScaleKeys()
					for(i = 0; i <= numgrades; i++) num[i] = den[i] = 0;
					break;
				case 6: (*Scale)[NumberScales].interval = interval = strtod(curr_arg,NULL); break;
				case 7: (*Scale)[NumberScales].basefreq = strtod(curr_arg,NULL); break;
				case 8: (*Scale)[NumberScales].basekey = basekey = (int) atol(curr_arg);
					if(TraceMicrotonality) 
						BPPrintMessage(0,odInfo,"\nCreating key numbers for « %s » (scale #%d) with base key #%d:\n%s\n",name,NumberScales,basekey,key_numbers);
					if(strlen(key_numbers) > 0) {
						j = i_note = 0; key_number_string[0] = '\0';
						for(i = 1; i < strlen(key_numbers); i++) {
							c = key_numbers[i];
							if(c != ' ' && c != 'k') key_number_string[j++] = c;
							else if(j > 0) { // 2026-12-28 The last number, before 'k', was not stored - fixed by Claude
								if(i_note > numgrades) break;
								key_number_string[j] = '\0';
								key = atoi(key_number_string);
								if(key >= basekey) key = key - basekey;
								(*((*Scale)[NumberScales].keys))[i_note] = key;
								if(trace_each_scale) 
									BPPrintMessage(0,odInfo,"Creating i_note = %d key = %d\n",i_note,key);
								j = 0; i_note++;
								}
							if(c == 'k') break;
							}
						}
					j = i_note = j_note  = numnotes = 0;
					if(TraceMicrotonality) 
						BPPrintMessage(0,odInfo,"Loading note names for « %s » (scale #%d):\n%s\n",name,NumberScales,note_names);
					for(i = 1; i < strlen(note_names); i++) {
						c = note_names[i];
						this_note[j] = '\0';
						if(c == '/') break;
						if(c != ' ' && c != '/') this_note[j++] = c;
						else {
							ptr = NULL;
							MystrcpyStringToHandle(&ptr,this_note);
							(*((*Scale)[NumberScales].notenames))[j_note] = ptr;
							if(strcmp(*ptr,"•") != 0) {
								(*((*Scale)[NumberScales].keyclass))[i_note] = j_note;
								numnotes++;
								if(trace_each_scale)
									BPPrintMessage(0,odInfo,"Creating note %d = %s, keyclass = %d\n",i_note,this_note,(*((*Scale)[NumberScales].keyclass))[i_note]);
								i_note++; j_note++;
								}
							else {
								if(trace_each_scale)
									BPPrintMessage(0,odInfo,"Creating %s, keyclass = %d\n",this_note,j_note);
								j_note++;
								}
							j = 0; 
							}
						}
					// 2026-11-19 The name before the closing '/' (the last grade, e.g. 2/1) was not stored, so 'notenames[numgrades]' was NULL. It is used only by ExportSCL(), and is not counted as a note - fixed by Claude
					if(j > 0 && j_note <= numgrades) {
						ptr = NULL;
						MystrcpyStringToHandle(&ptr,this_note);
						(*((*Scale)[NumberScales].notenames))[j_note] = ptr;
						}
					if(numnotes == 0) {
						NumberScales--;
						return MISSED;
						}
					(*Scale)[NumberScales].numnotes =  numnotes;		
					(*((*Scale)[NumberScales].keyclass))[numnotes] = (*((*Scale)[NumberScales].keyclass))[0];
					if(strlen(fractions) > 0) {
						if(TraceMicrotonality)
							BPPrintMessage(0,odInfo,"Loading note ratios for « %s » (scale #%d):\n%s\n",name,NumberScales,fractions);
						j = i_note = 0;
						numerator = TRUE;
						for(i = 1; i < strlen(fractions); i++) {
							c = fractions[i];
							if(c == ']') break;
							if(c != ' ' && c != ']') this_fraction_arg[j++] = c;
							else {
								this_fraction_arg[j] = '\0';
								if(numerator)
									num[i_note] = atoi(this_fraction_arg);
								else {
									den[i_note] = atoi(this_fraction_arg);
									if(trace_each_scale) 
										BPPrintMessage(0,odInfo,"Creating position = %d ratio %d/%d\n",i_note,num[i_note],den[i_note]);
									i_note++;
									}
								numerator = 1 - numerator;
								j = 0;
								}
							}
						}
					break;
				default:
					if(n_args > 8) {
						if((n_args - 9) >= numgrades) {
							BPPrintMessage(0,odError,"\n=> This GEN51 function table is incorrect because it contains more than %d ratios:\n%s\n",numgrades,line);
							NumberScales--;
							return(OK);
							}
						(*((*Scale)[NumberScales].tuningratio))[n_args-9] = strtod(curr_arg,NULL);
						if(trace_each_scale)
							BPPrintMessage(0,odInfo,"position = %d, floating ratio = %.3f\n",n_args-9,(*((*Scale)[NumberScales].tuningratio))[n_args-9]);
						}
					break;
				}
			for(i = 0; i < MAXLIN; i++) curr_arg[i] = '\0';
			}
		else {
			space = FALSE;
			curr_arg[strlen(curr_arg)] = c; 
			}
		}
	n_args++;
	if((n_args - 8) < (numgrades + 1)) {
		BPPrintMessage(0,odError,"\n=> This GEN51 function table is incorrect because it contains %d ratios instead of %d:\n%s\n",(n_args - 8),(numgrades +1),line);
		NumberScales--;
		return(OK);
		}
	int i_scale = NumberScales;
	if(strlen(baseoctave_string) == 0) baseoctave = 4;
	else baseoctave = (int) atol(baseoctave_string);
	if(baseoctave <= 0 || baseoctave > 14) baseoctave = 4;
	(*Scale)[i_scale].baseoctave = baseoctave;
	if(trace_each_scale)
		BPPrintMessage(0,odInfo,"\nbaseoctave_string = « %s » (*Scale)[i_scale].baseoctave = %d\n",baseoctave_string,baseoctave);
	(*((*Scale)[i_scale].tuningratio))[n_args-9] = strtod(curr_arg,NULL);
	if(strlen(name) > 0) my_sprintf(label,"%s",name);
	else my_sprintf(label,"scale_%d",i_scale); // Name by default
	(*Scale)[i_scale].label = (char**) GiveSpace((Size)(1 + strlen(label) * sizeof(char)));
	MystrcpyStringToHandle(&((*Scale)[i_scale].label),label);
	if(TraceMicrotonality) {
		BPPrintMessage(0,odInfo,"👉 Microtonal scale #%d \"%s\" loaded from tonality resources:  %d grades, %d notes\n",i_scale,*((*Scale)[i_scale].label),(*Scale)[i_scale].numgrades,numnotes);
		BPPrintMessage(0,odInfo,"Deviations are the corrections in cents from a 12-tone equal temperament scale\n");
		BPPrintMessage(0,odInfo,"Blockkey shift is the additional correction for matching the note to a 12-tone equal temperament scale\n\n");
	/*	if(numgrades <= 12) BPPrintMessage(0,odInfo,"12 tones\n");
		else BPPrintMessage(0,odInfo,"%d tones\n",numgrades);*/
		}
	blockkey_temp_freq = (*Scale)[i_scale].basefreq * exp((9. / 12) * log((*Scale)[i_scale].interval));
	
	if(strlen(fractions) > 0) { // Use fractions to calculate ratios more accurately
		for(i = 0; i <= (*Scale)[i_scale].numgrades; i++) {
			if(num[i] > 0 && den[i] > 0)
				(*((*Scale)[i_scale].tuningratio))[i] = ((double) num[i]) / den[i];
			}
		}

	if(basekey != C4key && !WarnedBasedKey) {
		BPPrintMessage(0,odError,"👉 The base key of your microtonal scale ‘%s’ (%d) is not the ‘C4’ (60) used by default\n",*((*Scale)[i_scale].label),basekey);
		BPPrintMessage(0,odInfo,"--> This may be the case with other scales. Check that it meets the requirements of your MIDI output device!\n");
		WarnedBasedKey = TRUE;
		}

	// note 2
	// Fill the table of cent corrections that will be used for MIDI microtonality
	
	int check_corrections = FALSE;
	SetScaleKeys(i_scale);
	for(key = 0; key < MAXKEY; key++) {
		keyclass = ScaleKeyClass(i_scale,key,&octave);
		if(keyclass < 0) { // Not used by the scale
			(*(*Scale)[i_scale].deviation)[key] = (*(*Scale)[i_scale].blockkey_shift)[key] = 0;
			continue;
			}
		strcpy(name,*((*(*Scale)[i_scale].notenames)[keyclass]));
		temp_note = modulo(key - basekey, 12);
		temp_octave = baseoctave + floor((((double)key - basekey)) / 12);
		temp_pitch = (*Scale)[i_scale].basefreq * pow(2,((double)temp_note/12)) * pow(2,temp_octave - baseoctave);
		if(check_corrections) BPPrintMessage(0,odInfo,"‘%s’ temp_pitch = %.3f, keyclass = %d octave = %d, interval = %.3f\n",name,temp_pitch,keyclass,octave,interval);
		pitch_ratio = (*((*Scale)[i_scale].tuningratio))[keyclass];
	/*	double n = log(pitch_ratio * pow(interval,octave - baseoctave)) / log(interval);
		frequency = (*Scale)[i_scale].basefreq  * pow(interval,n); */
		frequency = (*Scale)[i_scale].basefreq  * pitch_ratio * pow(interval,(octave - baseoctave));
		keyclass_near = round(12. * log2(pitch_ratio));
	//	frequency_near = (*Scale)[i_scale].basefreq  * pow(2,((double) keyclass_near / 12)) * pow(interval,(octave - baseoctave));
		(*(*Scale)[i_scale].blockkey_shift)[key] = (short) 1200. * log2(pow(2,((double) keyclass_near / 12)) / pitch_ratio);
		if(check_corrections) BPPrintMessage(0,odInfo,"temp_pitch = %.3f, frequency = %.3f, pitch_ratio = %.3f\n",temp_pitch,frequency,pitch_ratio);
		(*(*Scale)[i_scale].deviation)[key] = (short) (1200. * log2(frequency/temp_pitch));
		if(TraceMicrotonality) {
			BPPrintMessage(0,odInfo,"key #%d \"%s\" deviation %d c, [oct %d] %.3f Hz -> [oct %d] %.3f Hz, blockkey shift %d c\n",key,name,(*(*Scale)[i_scale].deviation)[key],temp_octave,temp_pitch,octave,frequency,(*(*Scale)[i_scale].blockkey_shift)[key]);
			}
		}
	if(TraceMicrotonality) {
		// for(i = 0; i <= (*Scale)[i_scale].numgrades; i++)
		//	BPPrintMessage(0,odInfo,"%.3f ",(*((*Scale)[i_scale].tuningratio))[i]);
		if(strlen(note_names) > 0) BPPrintMessage(0,odInfo,"\nNames of the %d notes in this scale: %s",numnotes,note_names);
		BPPrintMessage(0,odInfo,"\nWith 'interval' = %.3f, 'basefreq' = %.3f Hz, 'basekey' = %d and 'baseoctave' = %d\n",(*Scale)[i_scale].interval,(*Scale)[i_scale].basefreq,(*Scale)[i_scale].basekey,(*Scale)[i_scale].baseoctave);
		BPPrintMessage(0,odInfo,"A4 frequency of a tempered scale with the same 'basefreq' and 'interval' would be %.3f Hz\n",blockkey_temp_freq);
		PrintThisNote(-1,DefaultBlockKey,-1,-1,Message);
		BPPrintMessage(0,odInfo,"Frequency will be blocked for the base note key #%d = ‘%s’, but this may be changed in performance controls: \"_scale(some_scale, blockkey)\"\n",DefaultBlockKey,Message);
		}
	return(OK);
	}


// note 4
double GetPitchWithScale(int i_scale, int kcurrentinstance, int key, double cents, int blockkey) {
	int this_block_key, i_note, temp_note,note_class, octave, temp_octave,keyclass,blockkey_pitch_class, numgrades, numnotes, basekey, basekeyclass, baseoctave, delta_key, pitchbend_master;
	double basefreq, blockkey_pitch_ratio, blockkey_correction, basekey_ratio, diapason_correction, interval, n, frequency;
	char this_key[100];
	
	int check_getpitch = FALSE;

	if(i_scale > NumberScales) { 
		BPPrintMessage(0,odError,"\n=> Scale number %d is out of range (maximum %d). No Csound score produced\n\n",i_scale,NumberScales);
		return(Infpos);
		}
	if(key < 0 || key > 127) {
		BPPrintMessage(0,odError,"\n=> Key #%d is out of range [0..127]. No Csound score produced\n\n",key);
		return(Infpos);
		}
	numgrades = (*Scale)[i_scale].numgrades; // Most often 12
	numnotes = (*Scale)[i_scale].numnotes; // Most often 12
	interval = (*Scale)[i_scale].interval; // Most often 2
	basekey = (*Scale)[i_scale].basekey; // Starting point of scale ratios  (most often 60). Not used here.
	basefreq = (*Scale)[i_scale].basefreq; // Frequency of base key
	baseoctave = (*Scale)[i_scale].baseoctave;
	
	if(!ToldAboutScale && !TraceMicrotonality) {
		MystrcpyHandleToString(0,0,Message,(*Scale)[i_scale].label);
		BPPrintMessage(0,odInfo,"👉 Custom scale \"%s\" (and maybe more scales) used for microtonality\n",Message);
		ToldAboutScale = TRUE;
		}
	keyclass = ScaleKeyClass(i_scale,key,&octave);
	if(keyclass < 0) KeyNotInScale(i_scale,key); // Its deviation is 0
	temp_note = modulo(key - basekey, 12);
	temp_octave = baseoctave + floor((double) (key - basekey) / 12);
	frequency = (*Scale)[i_scale].basefreq * pow(2,((double)temp_note/12)) * pow(2,temp_octave - baseoctave);
	
	basekey_ratio = (*((*Scale)[i_scale].tuningratio))[0];
	frequency = frequency * basekey_ratio;
	diapason_correction = A4freq / 440.; 
	frequency = frequency * diapason_correction;
	frequency = frequency * pow(2, ((double) cents / 1200.));

	if(blockkey == 0) blockkey = DefaultBlockKey;

	// int correction = (*(*Scale)[i_scale].deviation)[key] - (*(*Scale)[i_scale].deviation)[blockkey];
	int correction = (*(*Scale)[i_scale].deviation)[key] + (*(*Scale)[i_scale].blockkey_shift)[blockkey];
	frequency = frequency * pow(2.,((double) correction / 1200.));

	PrintThisNote(i_scale,key,0,-1,this_key);
	trim_digits_after_key_hash(this_key); // Remove the octave number after key#xx

	if(TraceMicrotonality) {
		pitchbend_master = (int) PitchbendStart(kcurrentinstance);
		if(pitchbend_master > 0 && pitchbend_master < 16384) pitchbend_master -= DEFTPITCHBEND;
		else pitchbend_master = 0;
		BPPrintMessage(0,odInfo,"§ key %d: \"%s\" octave %d scale #%d, block key %d, corr %d cents, freq %.3f Hz\n",key,this_key,octave,i_scale,blockkey,correction,frequency);
		if(pitchbend_master != 0) BPPrintMessage(0,odInfo,"--> with additional pitchbend value of %d\n",pitchbend_master);
		}

	if(check_getpitch) BPPrintMessage(0,odInfo,"• key = %d, C4key = %d, basekey = %d, basefreq = %.3f baseoctave = %d, numgrades = %d interval = %.3f, keyclass = %d, diapason_correction = %.4f blockkey = %d, correction = %d, octave = %d, cents = %.1f, frequency = %.3f Hz\n",key,C4key,(*Scale)[i_scale].basekey,basefreq,baseoctave,numgrades,interval,keyclass,diapason_correction,blockkey,correction,octave,cents,frequency);

	return frequency;
	}

