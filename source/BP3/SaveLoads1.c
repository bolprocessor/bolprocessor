// SaveLoads1.c (BP3) 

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


#ifndef _H_BP3
#include "-BP3.h"
#endif

#include "-BP3decl.h"
// Comments "// note N (real-time Csound)" in this file refer to the numbered notes of the technical description of real-time Csound: https://bolprocessor.org/tech-analysis-of-real-time-csound/
// Comments "// note N (microtonality)" in this file refer to the numbered notes of the technical description of this algorithm: https://bolprocessor.org/tech-analysis-of-microtonality/

int trace_load_settings = 0;
int trace_load_prototypes = 0;
int trace_load_csound_instruments = 0;
int trace_load_scales = 0;


static char *ReadWholeFile(const char*);
static cJSON *CsJsonValue(cJSON*,const char*);
static int CsJsonNumber(cJSON*,const char*,double*);
static const char *CsJsonString(cJSON*,const char*);

int LoadTonality(void) {
	// 2026-11-12 Tonality resource files ("-to") are in JSON format. A file in the former format is still read, with a warning.
	char line[MAXLIN];
	char *json_data,*p;
	FILE *tofile;
	int result;

	// Check whether file is being saved
	my_sprintf(line,"%s_lock",FileName[wTonality]);
	tofile = my_fopen(0,line,"r");
	if(tofile != NULL) {
		my_fclose(tofile);
		BPPrintMessage(0,odError,"\n=> As the tonality file was locked I waited for 3 seconds...\n");
		delay(3);
		}
	json_data = ReadWholeFile(FileName[wTonality]);
	if(json_data == NULL) return(LoadTonalityOldFormat()); // Reports the error
	p = json_data;
	if((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3; // UTF-8 byte order mark
	while(isspace((unsigned char)(*p))) p++;
	if(*p != '{') {
		free(json_data);
		BPPrintMessage(0,odError,"=> Tonality file ‘%s’ is in the old format. It will be converted to JSON when any page of the PHP interface is opened, if it is in the ‘tonality_resources’ or ‘tonality_resources_private’ folder\n",FileName[wTonality]);
		return(LoadTonalityOldFormat());
		}
	result = LoadTonalityJSON(p);
	free(json_data);
	return(result);
	}


static int ToAppend(char **p_s,size_t *p_size,const char *text) {
	// Appends 'text' to the string *p_s allocated with malloc(), whose size is *p_size
	size_t length,needed;
	char *s;

	length = ((*p_s) == NULL) ? 0 : strlen(*p_s);
	needed = length + strlen(text) + 1;
	if((*p_s) == NULL || needed > (*p_size)) {
		if((*p_size) < needed) (*p_size) = needed + 256;
		s = (char*) realloc((*p_s),(*p_size));
		if(s == NULL) return(ABORT);
		if((*p_s) == NULL) s[0] = '\0';
		(*p_s) = s;
		}
	strcat((*p_s),text);
	return(OK);
	}

static void ToNumberString(double x,char *s,size_t size) {
	// Shortest text giving the same number when read with strtod()
	int precision;
	for(precision = 15; precision <= 17; precision++) {
		snprintf(s,size,"%.*g",precision,x);
		if(strtod(s,NULL) == x) return;
		}
	}

static int ToArrayString(cJSON *scale,const char *key,const char *open,const char *close,int pairs,char **p_s,size_t *p_size) {
	// Builds the line of the former format holding the array of 'key', e.g. "/C D E/" for NoteNames. Returns MISSED if 'key' is not found
	cJSON *array,*item,*sub;
	char number[64];
	int first;

	(*p_s)[0] = '\0';
	array = CsJsonValue(scale,key);
	if(!cJSON_IsArray(array)) return(MISSED);
	if(ToAppend(p_s,p_size,open) != OK) return(ABORT);
	first = TRUE;
	cJSON_ArrayForEach(item,array) {
		if(pairs && cJSON_IsArray(item)) { // Fractions [numerator, denominator]
			cJSON_ArrayForEach(sub,item) {
				if(!first && ToAppend(p_s,p_size," ") != OK) return(ABORT);
				first = FALSE;
				ToNumberString(sub->valuedouble,number,sizeof(number));
				if(ToAppend(p_s,p_size,number) != OK) return(ABORT);
				}
			continue;
			}
		if(!first && ToAppend(p_s,p_size," ") != OK) return(ABORT);
		first = FALSE;
		if(cJSON_IsString(item)) {
			if(ToAppend(p_s,p_size,item->valuestring) != OK) return(ABORT);
			}
		else {
			ToNumberString(item->valuedouble,number,sizeof(number));
			if(ToAppend(p_s,p_size,number) != OK) return(ABORT);
			}
		}
	if(ToAppend(p_s,p_size,close) != OK) return(ABORT);
	return(OK);
	}

int LoadTonalityJSON(const char *json_text) {
	// Reads a tonality resource file in JSON format. Values are found by their "key". Called by LoadTonality()
	// Each scale is passed to CreateMicrotonalScale() with the strings of the former format, as in LoadTonalityOldFormat()
	const char *table_keys[] = {"TableNumber","TableStart","TableSize","TableGEN","NumGrades","Interval","BaseFrequency","BaseKey"};
	char *table,*note_names,*key_numbers,*fractions;
	size_t table_size,names_size,keys_size,fractions_size;
	char name[MAXLIN],baseoctave_string[10],number[64];
	const char *s;
	cJSON *json,*scales,*scale,*ratios,*item;
	double x;
	int i,i_scale,result;

	BPPrintMessage(0,odInfo, "Loading tonality: %s\n", FileName[wTonality]);
	i_scale = 0;
	table_size = names_size = keys_size = fractions_size = 256;
	table = (char*) malloc(table_size);
	note_names = (char*) malloc(names_size);
	key_numbers = (char*) malloc(keys_size);
	fractions = (char*) malloc(fractions_size);
	json = NULL;
	if(table == NULL || note_names == NULL || key_numbers == NULL || fractions == NULL) goto QUIT;
	json = cJSON_Parse(json_text);
	if(json == NULL) {
		BPPrintMessage(0,odError,"=> Could not parse JSON in tonality file %s, near: %.40s\n",FileName[wTonality],cJSON_GetErrorPtr());
		goto QUIT;
		}
	scales = CsJsonValue(json,"Scales");
	if(scales != NULL && !cJSON_IsArray(scales)) {
		BPPrintMessage(0,odError,"=> The list of tonal scales should be an array\n");
		goto QUIT;
		}
	cJSON_ArrayForEach(scale,scales) {
		ratios = CsJsonValue(scale,"Ratios");
		if(!cJSON_IsArray(ratios)) continue; // No table: the scale is ignored, as in the former format
		s = CsJsonString(scale,"ScaleName");
		snprintf(name,sizeof(name),"%s",(s == NULL) ? "" : s);
		if(ToArrayString(scale,"NoteNames","/","/",FALSE,&note_names,&names_size) == ABORT) goto QUIT;
		if(ToArrayString(scale,"KeyNumbers","k","k",FALSE,&key_numbers,&keys_size) == ABORT) goto QUIT;
		if(ToArrayString(scale,"Fractions","[","]",TRUE,&fractions,&fractions_size) == ABORT) goto QUIT;
		baseoctave_string[0] = '\0';
		if(CsJsonNumber(scale,"BaseOctave",&x) == OK) snprintf(baseoctave_string,sizeof(baseoctave_string),"%d",(int) x);
		// The GEN51 table line "f2 0 128 -51 numgrades interval basefrequency basekey ratio ratio ..."
		table[0] = '\0';
		if(ToAppend(&table,&table_size,"f") != OK) goto QUIT;
		for(i = 0; i < 8; i++) {
			x = 0.;
			CsJsonNumber(scale,table_keys[i],&x);
			ToNumberString(x,number,sizeof(number));
			if(i > 0 && ToAppend(&table,&table_size," ") != OK) goto QUIT;
			if(ToAppend(&table,&table_size,number) != OK) goto QUIT;
			}
		cJSON_ArrayForEach(item,ratios) {
			ToNumberString(item->valuedouble,number,sizeof(number));
			if(ToAppend(&table,&table_size," ") != OK || ToAppend(&table,&table_size,number) != OK) goto QUIT;
			}
		if(trace_load_scales) BPPrintMessage(0,odInfo, "table line = [%s]\n",table);
		// note 1 (microtonality)
		result = CreateMicrotonalScale(table,name,note_names,key_numbers,fractions,baseoctave_string);
		if(result == OK) i_scale++;
		}
	if(i_scale > 0) {
		BPPrintMessage(0,odInfo,"%d tonal scale(s) found\n\n",i_scale);
		}

QUIT:
	cJSON_Delete(json);
	free(table); free(note_names); free(key_numbers); free(fractions);
	return OK;
	}


int LoadTonalityOldFormat(void) {
	int result,length;
	char name[MAXLIN], note_names[MAXLIN], key_numbers[MAXLIN], fractions[MAXLIN], baseoctave_string[10];
	char **p_line, **p_completeline;
	long pos = 0L;
	int found = 0;
	FILE *csfile;
	p_line = p_completeline = NULL;
	int i_scale = 0;
	strcpy(name,""); strcpy(note_names,""); strcpy(key_numbers,""); strcpy(baseoctave_string,"");
	csfile = my_fopen(1, FileName[wTonality], "r");
	if(csfile == NULL) {
		BPPrintMessage(0,odError, "=> Could not open tonality file: %s\n", FileName[wTonality]);
		goto ERREUR;
		}
	else BPPrintMessage(0,odInfo, "Loading tonality: %s\n", FileName[wTonality]);
	while(TRUE) {
		if(ReadOne(FALSE,FALSE,TRUE,csfile,TRUE,&p_line,&p_completeline,&pos) != OK) goto QUITTER;
		if(Mystrcmp(p_line,"_begin tables") == 0) {
			found = 1;
			break;
			}
		}
	if(!found) goto ERREUR;
	while(TRUE) {
		if(ReadOne(FALSE,FALSE,TRUE,csfile,TRUE,&p_line,&p_completeline,&pos) != OK) goto QUITTER;
		Strip(*p_line);
		if(strlen(*p_line) == 0) goto QUITTER; // Required because 'pos' is not incremented when reading an empty line
		if(Mystrcmp(p_line,"_end tables") == 0) break;
		if(trace_load_scales) BPPrintMessage(0,odInfo, "table line = [%s]\n",*p_line);
		if((*p_line)[0] == '"') { // This line contains the name of the next scale
			MystrcpyHandleToString((strlen(*p_line) - 2),1,name,p_line);
	//		BPPrintMessage(0,odInfo, "Name = [%s]\n",name);
			continue;
			}
		if((*p_line)[0] == '<') continue; // Ignore comments
		if((*p_line)[0] == '[') { // fractions
			MystrcpyHandleToString(strlen(*p_line),0,fractions,p_line);
			continue;
			}
		if((*p_line)[0] == 'c') continue; // Ignore comma
		if((*p_line)[0] == 's') continue; // Ignore series
		if((*p_line)[0] == '|') { // baseoctave
			MystrcpyHandleToString(strlen(*p_line)-2,1,baseoctave_string,p_line);
	//		BPPrintMessage(0,odInfo, "baseoctave_string = [%s]\n",baseoctave_string);
			continue;
			}
		if((*p_line)[0] == '/') { // This line contains note names for this scale
			MystrcpyHandleToString(strlen(*p_line),0,note_names,p_line);
			continue;
			}
		if((*p_line)[0] == 'k') { // This line contains key numbers for this scale
			MystrcpyHandleToString(strlen(*p_line),0,key_numbers,p_line);
			continue;
			}
		length = MyHandleLen(p_completeline);
		if(length > 0) {
			// note 1 (microtonality)
			result = CreateMicrotonalScale(*p_line,name,note_names,key_numbers,fractions,baseoctave_string);
			strcpy(name,""); strcpy(note_names,""); strcpy(key_numbers,""); strcpy(baseoctave_string,"");
			if(result == OK) i_scale++;
			}
		}
	if(i_scale > 0) {
		BPPrintMessage(0,odInfo,"%d tonal scale(s) found\n\n",i_scale);
		}

QUITTER:
	MyDisposeHandle((Handle *)&p_line);
	MyDisposeHandle((Handle *)&p_completeline);
	my_fclose(csfile);
ERREUR:
	return OK;
	}


static char *ReadWholeFile(const char*);
static FILE *OpenPrototypesExport(char*,size_t);
static void ClosePrototypesExport(FILE*,const char*);
static void CsoundResourcePath(const char*);

static void CsoundResourcePath(const char *name) {
	// 2026-11-19 Sets FileName[wCsoundResources] to the Csound resource file named in a sound-object prototypes file, relative to the root of the application (e.g. "csound_resources/-cs.Mozart"). The PHP interface keeps the files created or changed by the user in "csound_resources_private" (called "my_csound_resources" until 2026-11-20), and the fixed files of the distribution in "csound_resources". A file of "csound_resources_private" is taken first, as in the interface - by Claude
	const char *fixed = "csound_resources/";
	FILE *test;
	if(strncmp(name,fixed,strlen(fixed)) == 0) {
		my_sprintf(Message,"../csound_resources_private/%s",name + strlen(fixed));
		test = fopen(Message,"r");
		if(test != NULL) {
			fclose(test);
			strcpy(FileName[wCsoundResources],Message);
			return;
			}
		}
	my_sprintf(Message,"../%s",name);
	strcpy(FileName[wCsoundResources],Message);
	}

static char *ReadWholeFile(const char *filename) {
	// Returns the content of a file as a string to be freed, or NULL. Binary mode keeps the size right on Windows with CRLF line endings
	FILE *file;
	char *data;
	long size;
	size_t n;

	file = fopen(filename,"rb");
	if(file == NULL) return(NULL);
	if(fseek(file,0,SEEK_END) != 0 || (size = ftell(file)) < 0) {
		fclose(file);
		return(NULL);
		}
	rewind(file);
	data = (char*) malloc((size_t)size + 1);
	if(data == NULL) {
		fclose(file);
		return(NULL);
		}
	n = fread(data,1,(size_t)size,file);
	fclose(file);
	data[n] = '\0';
	return(data);
	}


int LoadCsoundInstruments(int checkversion,int tryname) {
	// 2026-11-12 Csound resource files ("-cs") are in JSON format. A file in the former format is still read, with a warning.
	char line[MAXLIN];
	char *json_data,*p;
	FILE* csfile;
	int result;

	if(trace_load_csound_instruments) BPPrintMessage(0,odInfo, "LoadCsoundInstruments(%d,%d)\n",checkversion,tryname);
	if(LoadedCsoundInstruments) {
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"Csound instruments file has already been loaded\n");
		return(OK);
		}
	// Check whether file is being saved
	my_sprintf(line,"%s_lock",FileName[wCsoundResources]);
	csfile = my_fopen(0,line,"r");
	if(csfile != NULL) {
		my_fclose(csfile);
		BPPrintMessage(0,odError,"\n=> As the Csound instruments file was locked I waited for 3 seconds...\n");
		delay(3);
		}
	json_data = ReadWholeFile(FileName[wCsoundResources]);
	if(json_data == NULL) return(LoadCsoundInstrumentsOldFormat(checkversion,tryname));
	p = json_data;
	if((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3; // UTF-8 byte order mark
	while(isspace((unsigned char)(*p))) p++;
	if(*p != '{') {
		free(json_data);
		BPPrintMessage(0,odError,"=> Csound resource file ‘%s’ is in the old format. It will be converted to JSON when any page of the PHP interface is opened, if it is in the ‘csound_resources’ folder\n",FileName[wCsoundResources]);
		return(LoadCsoundInstrumentsOldFormat(checkversion,tryname));
		}
	result = LoadCsoundInstrumentsJSON(p);
	free(json_data);
	return(result);
	}


static cJSON *CsJsonValue(cJSON*,const char*);
static int CsJsonNumber(cJSON*,const char*,double*);
static const char *CsJsonString(cJSON*,const char*);
static int CsStringToHandle(char***,const char*);

static cJSON *CsJsonValue(cJSON *object,const char *key) {
	// Returns the "value" of the item of 'object' whose "key" is 'key', or NULL. Labels are ignored.
	cJSON *item,*itemkey;
	if(object == NULL) return(NULL);
	cJSON_ArrayForEach(item,object) {
		if(!cJSON_IsObject(item)) continue;
		itemkey = cJSON_GetObjectItem(item,"key");
		if(cJSON_IsString(itemkey) && strcmp(itemkey->valuestring,key) == 0)
			return(cJSON_GetObjectItem(item,"value"));
		}
	return(NULL);
	}

static int CsJsonNumber(cJSON *object,const char *key,double *p_x) {
	// Sets *p_x if 'key' has a numeric value, and returns OK. Otherwise *p_x is unchanged and MISSED is returned.
	cJSON *value;
	char *end;
	double x;
	value = CsJsonValue(object,key);
	if(cJSON_IsNumber(value)) {
		(*p_x) = value->valuedouble;
		return(OK);
		}
	if(cJSON_IsString(value) && value->valuestring[0] != '\0') {
		x = strtod(value->valuestring,&end);
		if(end != value->valuestring) {
			(*p_x) = x;
			return(OK);
			}
		}
	return(MISSED);
	}

static const char *CsJsonString(cJSON *object,const char *key) {
	// Returns the string value of 'key', or NULL
	cJSON *value;
	value = CsJsonValue(object,key);
	if(cJSON_IsString(value)) return(value->valuestring);
	return(NULL);
	}

static int CsStringToHandle(char ***p_handle,const char *s) {
	// Copies 's' to the handle, which is resized or created
	char **ptr;
	ptr = (*p_handle);
	if(MySetHandleSize((Handle*)&ptr,(Size)(1L + strlen(s)) * sizeof(char)) != OK) return(ABORT);
	strcpy((*ptr),s);
	(*p_handle) = ptr;
	return(OK);
	}

// Values that are not found keep the defaults set by ResetCsoundInstrument()
#define CS_JSON_INT(object,key,target) if(CsJsonNumber(object,key,&x) == OK) target = (int) x
#define CS_JSON_FLOAT(object,key,target) if(CsJsonNumber(object,key,&x) == OK) target = x

int LoadCsoundInstrumentsJSON(const char *json_text) {
	// Reads a Csound resource file in JSON format. Values are found by their "key". Called by LoadCsoundInstruments()
	int i,ip,j,k,max_ins,chan,part,ins,ins2,result,length,i_table,ipmax,paramindex,paramnameindex;
	char **ptr;
	char key[MAXNAME];
	const char *s;
	CsoundParam **ptr3;
	cJSON *json,*instruments,*instrument;
	double x;
	char name[MAXLIN];
	const char *control[] = {"PitchBend","Volume","Pressure","Modulation","Panoramic"};

	json = NULL;
	iCsoundInstrument = 0;
	LoadOn++;
	CompiledRegressions = CompiledCsObjects = 0;
	result = MISSED;
	ptr = NULL;
	BPPrintMessage(0,odInfo,"Loading: %s\n",FileName[wCsoundResources]);
	json = cJSON_Parse(json_text);
	if(json == NULL) {
		BPPrintMessage(0,odError,"=> Could not parse JSON in Csound instruments file, near: %.40s\n",cJSON_GetErrorPtr());
		goto ERR;
		}
	// 2026-11-12 Channels are saved with key "WhichCsoundInstrumentForChannel[chan]". The former key "WhichCsoundInstrument[chan]" is still accepted. Parts are saved with key "WhichCsoundInstrumentForPart[part]" - fixed by Claude
	for(chan = 1; chan <= MAXCHAN; chan++) {
		WhichCsoundInstrumentForChannel[chan] = -1;
		my_sprintf(key,"WhichCsoundInstrument[%d]",chan);
		CS_JSON_INT(json,key,WhichCsoundInstrumentForChannel[chan]);
		my_sprintf(key,"WhichCsoundInstrumentForChannel[%d]",chan);
		CS_JSON_INT(json,key,WhichCsoundInstrumentForChannel[chan]);
		}
	for(part = 1; part <= MAXPARTS; part++) {
		WhichCsoundInstrumentForPart[part] = -1;
		my_sprintf(key,"WhichCsoundInstrumentForPart[%d]",part);
		CS_JSON_INT(json,key,WhichCsoundInstrumentForPart[part]);
		}
	s = CsJsonString(json,"CsoundOrchestraName");
	if(s == NULL) s = "";
	snprintf(CsoundOrchestraName,sizeof(CsoundOrchestraName),"%s",s);
	if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"CsoundOrchestraName = %s\n",CsoundOrchestraName);

	instruments = CsJsonValue(json,"CsInstruments");
	if(instruments != NULL && !cJSON_IsArray(instruments)) {
		BPPrintMessage(0,odError,"=> The list of Csound instruments should be an array\n");
		goto ERR;
		}
	max_ins = cJSON_GetArraySize(instruments); // 0 if instruments is NULL
	if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"max_ins = %d\n",max_ins);
	if(max_ins >= MAXINSTRUMENTS) {
		BPPrintMessage(0,odError,"=> Too many Csound instruments (%d)\n",max_ins);
		result = ABORT;
		goto QUIT;
		}
	if(max_ins > 0 && (result=ResizeCsoundInstrumentsSpace(max_ins)) != OK) goto ERR;
	result = MISSED;

	MaxParameters = 0;
	// 2026-11-27 The parameter names of instruments loaded before (e.g. the '-cs' file named by a '-so' file, replaced by a '-sc' file) must be forgotten: their indices were beyond the storage sized by the new MaxParameters ("=> Err. UpdateParameter(). i < 0 || i >= imax" in -da.tryCsoundObjects with SuperCollider) - fixed by Claude
	for(j = 0; j < MAXPARAMS; j++) ParamNameIndexToInstrument[j] = ParamNameIndexToParameter[j] = ParamIndexToIp[j] = -1;
	ins = 0;
	cJSON_ArrayForEach(instrument,instruments) {
		ResetCsoundInstrument(ins,YES,YES);
		s = CsJsonString(instrument,"CsInstrumentName");
		if(s == NULL) s = "";
		ptr = (*pp_CsInstrumentName)[ins];
		if(CsStringToHandle(&ptr,s) != OK) goto ERR;
		(*pp_CsInstrumentName)[ins] = ptr;
		if(trace_load_csound_instruments)
			BPPrintMessage(0,odInfo,"Loading Csound instrument %d = \"%s\" out of %d\n",(ins+1),(*((*pp_CsInstrumentName)[ins])),max_ins);
		s = CsJsonString(instrument,"CsInstrumentComment");
		if(s == NULL) s = "";
		ptr = (*pp_CsInstrumentComment)[ins];
		if(CsStringToHandle(&ptr,s) != OK) goto ERR;
		(*pp_CsInstrumentComment)[ins] = ptr;

		CS_JSON_INT(instrument,"iargmax",(*p_CsInstrument)[ins].iargmax);
		CS_JSON_INT(instrument,"CsInstrumentIndex",(*p_CsInstrumentIndex)[ins]);
		CS_JSON_INT(instrument,"CsDilationRatioIndex",(*p_CsDilationRatioIndex)[ins]);
		CS_JSON_INT(instrument,"CsAttackVelocityIndex",(*p_CsAttackVelocityIndex)[ins]);
		CS_JSON_INT(instrument,"CsReleaseVelocityIndex",(*p_CsReleaseVelocityIndex)[ins]);
		CS_JSON_INT(instrument,"CsPitchIndex",(*p_CsPitchIndex)[ins]);
		s = CsJsonString(instrument,"CsPitchFormat");
		if(s != NULL) {
			if(strcmp(s,"OPPC") == 0) (*p_CsPitchFormat)[ins] = OPPC;
			else if(strcmp(s,"OPD") == 0) (*p_CsPitchFormat)[ins] = OPD;
			else if(strcmp(s,"CPS") == 0) (*p_CsPitchFormat)[ins] = CPS;
			else if(strcmp(s,"IGNORER") == 0) (*p_CsPitchFormat)[ins] = IGNORER;
			else BPPrintMessage(0,odError,"=> Unknown pitch format ‘%s’ in Csound instrument ‘%s’\n",s,(*((*pp_CsInstrumentName)[ins])));
			}
		else CS_JSON_INT(instrument,"CsPitchFormat",(*p_CsPitchFormat)[ins]);
		CS_JSON_FLOAT(instrument,"pitchbendrange",(*p_CsInstrument)[ins].pitchbendrange);
		if((*p_CsInstrument)[ins].pitchbendrange == -1.) (*p_CsInstrument)[ins].pitchbendrange = (float) DeftPitchbendRange;
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"pitchbendrange = %.3f for instrument index = %d\n",(*p_CsInstrument)[ins].pitchbendrange,ins);

		CS_JSON_INT(instrument,"rPitchBend.islogx",(*p_CsInstrument)[ins].rPitchBend.islogx);
		CS_JSON_INT(instrument,"rPitchBend.islogy",(*p_CsInstrument)[ins].rPitchBend.islogy);
		CS_JSON_INT(instrument,"rVolume.islogx",(*p_CsInstrument)[ins].rVolume.islogx);
		CS_JSON_INT(instrument,"rVolume.islogy",(*p_CsInstrument)[ins].rVolume.islogy);
		CS_JSON_INT(instrument,"rPressure.islogx",(*p_CsInstrument)[ins].rPressure.islogx);
		CS_JSON_INT(instrument,"rPressure.islogy",(*p_CsInstrument)[ins].rPressure.islogy);
		CS_JSON_INT(instrument,"rModulation.islogx",(*p_CsInstrument)[ins].rModulation.islogx);
		CS_JSON_INT(instrument,"rModulation.islogy",(*p_CsInstrument)[ins].rModulation.islogy);
		CS_JSON_INT(instrument,"rPanoramic.islogx",(*p_CsInstrument)[ins].rPanoramic.islogx);
		CS_JSON_INT(instrument,"rPanoramic.islogy",(*p_CsInstrument)[ins].rPanoramic.islogy);

		CS_JSON_INT(instrument,"CsPitchBendStartIndex",(*p_CsPitchBendStartIndex)[ins]);
		CS_JSON_INT(instrument,"CsVolumeStartIndex",(*p_CsVolumeStartIndex)[ins]);
		CS_JSON_INT(instrument,"CsPressureStartIndex",(*p_CsPressureStartIndex)[ins]);
		CS_JSON_INT(instrument,"CsModulationStartIndex",(*p_CsModulationStartIndex)[ins]);
		CS_JSON_INT(instrument,"CsPanoramicStartIndex",(*p_CsPanoramicStartIndex)[ins]);
		CS_JSON_INT(instrument,"CsPitchBendEndIndex",(*p_CsPitchBendEndIndex)[ins]);
		CS_JSON_INT(instrument,"CsVolumeEndIndex",(*p_CsVolumeEndIndex)[ins]);
		CS_JSON_INT(instrument,"CsPressureEndIndex",(*p_CsPressureEndIndex)[ins]);
		CS_JSON_INT(instrument,"CsModulationEndIndex",(*p_CsModulationEndIndex)[ins]);
		CS_JSON_INT(instrument,"CsPanoramicEndIndex",(*p_CsPanoramicEndIndex)[ins]);

		CS_JSON_INT(instrument,"pitchbendtable",(*p_CsInstrument)[ins].pitchbendtable);
		CS_JSON_INT(instrument,"volumetable",(*p_CsInstrument)[ins].volumetable);
		CS_JSON_INT(instrument,"pressuretable",(*p_CsInstrument)[ins].pressuretable);
		CS_JSON_INT(instrument,"modulationtable",(*p_CsInstrument)[ins].modulationtable);
		CS_JSON_INT(instrument,"panoramictable",(*p_CsInstrument)[ins].panoramictable);

		CS_JSON_INT(instrument,"pitchbendGEN",(*p_CsInstrument)[ins].pitchbendGEN);
		CS_JSON_INT(instrument,"volumeGEN",(*p_CsInstrument)[ins].volumeGEN);
		CS_JSON_INT(instrument,"pressureGEN",(*p_CsInstrument)[ins].pressureGEN);
		CS_JSON_INT(instrument,"modulationGEN",(*p_CsInstrument)[ins].modulationGEN);
		CS_JSON_INT(instrument,"panoramicGEN",(*p_CsInstrument)[ins].panoramicGEN);

		// MIDI -> Csound mapping points: [0..2] MIDI values, [3..5] Csound values
		for(k = 0; k < 6; k++) {
			my_sprintf(key,"Cs%s[%d]",control[0],k);
			CS_JSON_FLOAT(instrument,key,(*(p_CsPitchBend[k]))[ins]);
			my_sprintf(key,"Cs%s[%d]",control[1],k);
			CS_JSON_FLOAT(instrument,key,(*(p_CsVolume[k]))[ins]);
			my_sprintf(key,"Cs%s[%d]",control[2],k);
			CS_JSON_FLOAT(instrument,key,(*(p_CsPressure[k]))[ins]);
			my_sprintf(key,"Cs%s[%d]",control[3],k);
			CS_JSON_FLOAT(instrument,key,(*(p_CsModulation[k]))[ins]);
			my_sprintf(key,"Cs%s[%d]",control[4],k);
			CS_JSON_FLOAT(instrument,key,(*(p_CsPanoramic[k]))[ins]);
			}
		// Additional parameters. ResetCsoundInstrument() has set paramlist = NULL and ipmax = 0
		ipmax = 0;
		CS_JSON_INT(instrument,"ipmax",ipmax);
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"ipmax = %d ins = %d\n",ipmax,ins);
		if(ipmax < 1) {
			ins++;
			continue;
			}
		if((ptr3=(CsoundParam**) GiveSpace((Size)(ipmax * sizeof(CsoundParam)))) == NULL) goto ERR;
		(*p_CsInstrument)[ins].paramlist = ptr3;
		(*p_CsInstrument)[ins].ipmax = ipmax;
		for(ip = 0; ip < ipmax; ip++) {
			(*((*p_CsInstrument)[ins].paramlist))[ip].name = NULL;
			(*((*p_CsInstrument)[ins].paramlist))[ip].comment = NULL;
			ResetMoreParameter(ins,ip);
			}
		for(ip = 0; ip < ipmax; ip++) {
			my_sprintf(key,"paramlist[%d].name",ip);
			s = CsJsonString(instrument,key);
			if(s == NULL || s[0] == '\0') {
				BPPrintMessage(0,odError,"=> Error loading Csound instruments: the name of an additional parameter is missing\n");
				goto ERR;
				}
			if(trace_load_csound_instruments)
				BPPrintMessage(0,odInfo,"-> Name: \"%s\", instrument index = %d\n",s,ins);
			ptr = NULL;
			if(CsStringToHandle(&ptr,s) != OK) goto ERR;
			(*((*p_CsInstrument)[ins].paramlist))[ip].name = ptr;
			snprintf(name,sizeof(name),"%s",s); // FixStringConstant() modifies its argument
			paramnameindex = FixStringConstant(name);
			if(paramnameindex >= 0) {
				for(j = 0; j < MAXPARAMS; j++) {
					ins2 = ParamNameIndexToInstrument[j];
					if(ins2 < 0) continue;
					if((paramnameindex == j) && (ins2 != ins)) {
						BPPrintMessage(0,odError,"=> Additional parameter « %s » was used by Csound instrument « %s ». We'll now attribute it to « %s ».\n",s,(*((*pp_CsInstrumentName)[ins2])),(*((*pp_CsInstrumentName)[ins])));
						break;
						}
					}
				(*((*p_CsInstrument)[ins].paramlist))[ip].nameindex = paramnameindex;
				ParamNameIndexToInstrument[paramnameindex] = (*p_CsInstrumentIndex)[ins];
				MaxParameters++;
				paramindex = MaxParameters + IPANORAMIC;
				ParamNameIndexToParameter[paramnameindex] = paramindex;
				ParamIndexToIp[MaxParameters + IPANORAMIC] = ip;
				if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"@@@ ip = %d, paramnameindex = %d, paramindex = %d, MaxParameters = %d\n",ip,paramnameindex,paramindex,MaxParameters);
				}
			else BPPrintMessage(0,odError,"=> Error loading Csound instruments: the name of an additional parameter « %s » could not be attributed to Csound instrument « %s »\n",s,(*((*pp_CsInstrumentName)[ins])));
			my_sprintf(key,"paramlist[%d].comment",ip);
			s = CsJsonString(instrument,key);
			if(s == NULL || s[0] == '\0') s = " "; // As in the former format
			ptr = NULL;
			if(CsStringToHandle(&ptr,s) != OK) goto ERR;
			(*((*p_CsInstrument)[ins].paramlist))[ip].comment = ptr;
			// Values not found keep the defaults set by ResetMoreParameter()
			my_sprintf(key,"paramlist[%d].startindex",ip);
			CS_JSON_INT(instrument,key,(*((*p_CsInstrument)[ins].paramlist))[ip].startindex);
			my_sprintf(key,"paramlist[%d].endindex",ip);
			CS_JSON_INT(instrument,key,(*((*p_CsInstrument)[ins].paramlist))[ip].endindex);
			my_sprintf(key,"paramlist[%d].table",ip);
			CS_JSON_INT(instrument,key,(*((*p_CsInstrument)[ins].paramlist))[ip].table);
			my_sprintf(key,"paramlist[%d].defaultvalue",ip);
			CS_JSON_FLOAT(instrument,key,(*((*p_CsInstrument)[ins].paramlist))[ip].defaultvalue);
			my_sprintf(key,"paramlist[%d].GENtype",ip);
			CS_JSON_INT(instrument,key,(*((*p_CsInstrument)[ins].paramlist))[ip].GENtype);
			my_sprintf(key,"paramlist[%d].combinationtype",ip);
			s = CsJsonString(instrument,key);
			if(s != NULL) (*((*p_CsInstrument)[ins].paramlist))[ip].combinationtype = (strcmp(s,"MULT") == 0) ? MULT : ADD;
			else CS_JSON_INT(instrument,key,(*((*p_CsInstrument)[ins].paramlist))[ip].combinationtype);
			if((*((*p_CsInstrument)[ins].paramlist))[ip].combinationtype == MULT
					&& fabs((*((*p_CsInstrument)[ins].paramlist))[ip].defaultvalue) < 0.01) {
				BPPrintMessage(0,odError,"=> In instrument %ld a default parameter value '%.3f' was replaced with '1' because its combination mode is multiplicative",(long)(*p_CsInstrumentIndex)[ins],(*((*p_CsInstrument)[ins].paramlist))[ip].defaultvalue);
				(*((*p_CsInstrument)[ins].paramlist))[ip].defaultvalue = 1.;
				}
			}
		ins++;
		}
	if(ins > 0) BPPrintMessage(0,odInfo,"%d Csound instrument(s) found\n",ins);
	else BPPrintMessage(0,odInfo,"No Csound instrument was found. The default one will be used.\n");
	// note 19 (real-time Csound)
	// 2026-11-16: the orchestra matters, since the instruments of this file must match the ones it defines
	if(strlen(CsoundOrchestraName) > 0 && strcmp(CsoundOrchestraName,"no file") != 0)
		BPPrintMessage(0,odInfo,"%s named in this file: %s\n",(strstr(CsoundOrchestraName,".scd") != NULL) ? "SuperCollider SynthDef file" : "Csound orchestra",CsoundOrchestraName);
	else BPPrintMessage(0,odInfo,"No Csound orchestra is named in this file\n");

	// Csound tables, put on top of Csound scores
	result = OK;
	i_table = 0;
	for(k = 0; ; k++) {
		my_sprintf(key,"CsoundTables[%d]",k);
		s = CsJsonString(json,key);
		if(s == NULL) break;
		while(isspace((unsigned char)(*s))) s++;
		length = strlen(s);
		while(length > 0 && isspace((unsigned char)s[length - 1])) length--;
		if(length == 0) continue;
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo, "table line = [%.*s]\n",length,s);
		if(i_table >= MaxCsoundTables) {
			p_CsoundTables = (char****) IncreaseSpace((Handle)p_CsoundTables);
			MaxCsoundTables = (MyGetHandleSize((Handle)p_CsoundTables) / sizeof(char**));
			for(i = i_table; i < MaxCsoundTables; i++) (*p_CsoundTables)[i] = NULL;
			}
		if((ptr=(char**) GiveSpace((Size)((1L + length) * sizeof(char)))) == NULL) {
			result = MISSED;
			goto ERR;
			}
		memcpy((*ptr),s,length);
		(*ptr)[length] = '\0';
		(*p_CsoundTables)[i_table] = ptr;
		i_table++;
		}
	goto QUIT;

ERR:
	result = MISSED;
	BPPrintMessage(0,odError,"=> Error reading Csound instruments file:  %s\n",FileName[wCsoundResources]);

QUIT:
	if(json != NULL) cJSON_Delete(json);
	if(result == OK) {
		Created[wCsoundResources] = TRUE;
		LoadedCsoundInstruments = TRUE;
		DefaultScaleParam = -1; // Don't use scales until the _scale() instruction has been found
		}
	else {
		Created[wCsoundResources] = FALSE;
		BPPrintMessage(0,odError, "=> Error reading Csound instruments file:  %s\n", FileName[wCsoundResources]);
		EmergencyExit = TRUE;
		}
	if(iCsoundInstrument >= Jinstr) iCsoundInstrument = 0;
	LoadOn--;
	return(result);
	}

#undef CS_JSON_INT
#undef CS_JSON_FLOAT


int LoadCsoundInstrumentsOldFormat(int checkversion,int tryname) {
	// Reads a Csound resource file in the former line format. Called by LoadCsoundInstruments()
	int i,iv,ip,j,max_ins,max_chan,chan,ins,ins2,result,length,i_table,ipmax,paramindex,paramnameindex;
	char **ptr;
	CsoundParam **ptr3;
	long pos,x;
	char **p_line,**p_completeline;
	double r;
	FILE* csfile;

	if(LoadedCsoundInstruments) {
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"Csound instruments file has already been loaded\n");
		return(OK);
		}
	iCsoundInstrument = 0;
	LoadOn++;
	pos = ZERO;
	CompiledRegressions = CompiledCsObjects = 0;
	p_line = p_completeline = ptr = NULL;
	result = MISSED;

	BPPrintMessage(0,odInfo,"Opening Csound instruments file (old format): %s\n",FileName[wCsoundResources]);

	csfile = my_fopen(1,FileName[wCsoundResources],"r");
	if(csfile == NULL) {
		BPPrintMessage(0,odError,"=> Could not open Csound instruments file: %s\n",FileName[wCsoundResources]);
		goto ERR;
		}

	if(ReadOne(FALSE,FALSE,FALSE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
	BPPrintMessage(0,odInfo,"Loading: %s\n",FileName[wCsoundResources]);
	if(trace_load_csound_instruments) BPPrintMessage(0,odInfo, "Line = %s\n",*p_line);
	if(CheckVersion(&iv,p_line,FileName[wCsoundResources]) != OK) goto ERR;
	if(ReadOne(FALSE,TRUE,FALSE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
	// GetDateSaved(p_completeline,&(p_FileInfo[wCsoundResources]));
	if(ReadInteger(csfile,&max_chan,&pos) == MISSED) goto ERR;
	if(max_chan != MAXCHAN) {
		BPPrintMessage(0,odError,"=> This file is empty or in an unknown format\n");
		goto QUIT;
		}
	for(chan = 1; chan <= max_chan; chan++) {
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		WhichCsoundInstrumentForChannel[chan] = i;
		}
	for(chan = 1; chan <= MAXPARTS; chan++) WhichCsoundInstrumentForPart[chan] = -1; // 2026-11-12 Not in the old format - fixed by Claude
	if(iv > 11) {
		if(ReadOne(FALSE,TRUE,FALSE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
		MystrcpyHandleToString(MAXNAME,0,CsoundOrchestraName,p_completeline);
		}
	else CsoundOrchestraName[0] = '\0';
	if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"CsoundOrchestraName = %s\n",CsoundOrchestraName);
	if(ReadInteger(csfile,&max_ins,&pos) == MISSED) goto ERR;
	if(trace_load_csound_instruments) 
		BPPrintMessage(0,odInfo,"max_ins = %d\n",max_ins);
	if(max_ins < 0) {
		BPPrintMessage(0,odError,"=> This file is empty or in an unknown format\n");
		goto QUIT;
		}
	if(max_ins >= MAXINSTRUMENTS) {
		BPPrintMessage(0,odError,"=> Too many Csound instruments (%d)\n",max_ins);
		max_ins = 0; result = ABORT;
		goto QUIT;
		}
	if(max_ins > 0 && (result=ResizeCsoundInstrumentsSpace(max_ins)) != OK) goto ERR;
	result = MISSED;

	if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"Jinstr = %d\n",Jinstr);

	MaxParameters = 0;
	for(j = 0; j < MAXPARAMS; j++) ParamNameIndexToInstrument[j] = ParamNameIndexToParameter[j] = ParamIndexToIp[j] = -1; // 2026-11-27 Forget the parameters of instruments loaded before - fixed by Claude
	for(ins = 0; ins < max_ins; ins++) {
		ResetCsoundInstrument(ins,YES,YES);
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"ins = %d\n",ins);
		if(ReadOne(FALSE,TRUE,FALSE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
		if((*p_completeline)[0] != '\0') {
			MystrcpyHandleToString(MAXLIN,0,LineBuff,p_completeline);
			ptr = NULL;
			if(MySetHandleSize((Handle*)&ptr,(Size)(1L + MyHandleLen(p_completeline)) * sizeof(char)) != OK) goto ERR;
			MystrcpyHandleToHandle(0,&ptr,p_completeline);
			(*pp_CsInstrumentName)[ins] = ptr;
			}
		else strcpy((*((*pp_CsInstrumentName)[ins])),"");
		
		if(trace_load_csound_instruments)
			BPPrintMessage(0,odInfo,"Loading Csound instrument %d = \"%s\" out of %d\n",(ins+1),(*((*pp_CsInstrumentName)[ins])),max_ins);
		if(ReadOne(FALSE,TRUE,FALSE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;

		if((*p_completeline)[0] != '\0') {
			MystrcpyHandleToString(MAXLIN,0,LineBuff,p_completeline);
			ptr = NULL;
			if(MySetHandleSize((Handle*)&ptr,(Size)(1L + MyHandleLen(p_completeline)) * sizeof(char)) != OK) goto ERR;
			MystrcpyHandleToHandle(0,&ptr,p_completeline);
			(*pp_CsInstrumentComment)[ins] = ptr;
			}
		else strcpy((*((*pp_CsInstrumentComment)[ins])),"");
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].iargmax = i;
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"iargmax = %d\n",i);
		
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrumentIndex)[ins] = i;
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"CsInstrumentIndex = %d\n",i);
		
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsDilationRatioIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsAttackVelocityIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsReleaseVelocityIndex)[ins] = i;
		
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsPitchIndex)[ins] = i;
		
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsPitchFormat)[ins] = i;
		
		if(ReadFloat(csfile,&r,&pos) == MISSED) goto ERR;
		if(r == -1.) r = (float) DeftPitchbendRange;
		(*p_CsInstrument)[ins].pitchbendrange = r;
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"pitchbendrange = %.3f for instrument index = %d\n",r,ins);
		
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rPitchBend.islogx = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rPitchBend.islogy = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rVolume.islogx = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rVolume.islogy = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rPressure.islogx = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rPressure.islogy = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rModulation.islogx = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rModulation.islogy = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rPanoramic.islogx = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].rPanoramic.islogy = i;
		
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsPitchBendStartIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsVolumeStartIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsPressureStartIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsModulationStartIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsPanoramicStartIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsPitchBendEndIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsVolumeEndIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsPressureEndIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsModulationEndIndex)[ins] = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsPanoramicEndIndex)[ins] = i;
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"PanoramicEndIndex = %d\n",i);

		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].pitchbendtable = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].volumetable = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].pressuretable = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].modulationtable = i;
		if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
		(*p_CsInstrument)[ins].panoramictable = i;
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"panoramictable = %d\n",i);
		
		if(iv > 13) {
			if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
			(*p_CsInstrument)[ins].pitchbendGEN = i;
			if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
			(*p_CsInstrument)[ins].volumeGEN = i;
			if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
			(*p_CsInstrument)[ins].pressureGEN = i;
			if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
			(*p_CsInstrument)[ins].modulationGEN = i;
			if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
			(*p_CsInstrument)[ins].panoramicGEN = i;
			if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"panoramicGEN = %d\n",i);
			}
		else {
			(*p_CsInstrument)[ins].pitchbendGEN = (*p_CsInstrument)[ins].volumeGEN
				= (*p_CsInstrument)[ins].pressureGEN = (*p_CsInstrument)[ins].modulationGEN
				= (*p_CsInstrument)[ins].panoramicGEN = 7;
			}

		for(i = 0; i < 6; i++) {
			if(ReadFloat(csfile,&r,&pos) == MISSED) goto ERR;
			(*(p_CsPitchBend[i]))[ins] = r;
			if(ReadFloat(csfile,&r,&pos) == MISSED) goto ERR;
			(*(p_CsVolume[i]))[ins] = r;
			if(ReadFloat(csfile,&r,&pos) == MISSED) goto ERR;
			(*(p_CsPressure[i]))[ins] = r;
			if(ReadFloat(csfile,&r,&pos) == MISSED) goto ERR;
			(*(p_CsModulation[i]))[ins] = r;
			if(ReadFloat(csfile,&r,&pos) == MISSED) goto ERR;
			(*(p_CsPanoramic[i]))[ins] = r;
			}
		
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"ipmax = %d ins = %d\n",(*p_CsInstrument)[ins].ipmax,ins);
		
		for(ip = 0; ip < (*p_CsInstrument)[ins].ipmax; ip++) {
			if((*p_CsInstrument)[ins].paramlist == NULL) {
				BPPrintMessage(0,odError,"=> Err. LoadCsoundInstruments(). (*p_CsInstrument)[ins].paramlist == NULL");
				break;
				}
			ptr = (*((*p_CsInstrument)[ins].paramlist))[ip].name;
			MyDisposeHandle((Handle*)&ptr);
			(*((*p_CsInstrument)[ins].paramlist))[ip].name = NULL;
			ptr = (*((*p_CsInstrument)[ins].paramlist))[ip].comment;
			MyDisposeHandle((Handle*)&ptr);
			(*((*p_CsInstrument)[ins].paramlist))[ip].comment = NULL;
			}
		ptr3 = (*p_CsInstrument)[ins].paramlist;
		MyDisposeHandle((Handle*)&ptr3);
		(*p_CsInstrument)[ins].paramlist = NULL;
		(*p_CsInstrument)[ins].ipmax = 0;
		
		if(ReadInteger(csfile,&ipmax,&pos) == MISSED) goto ERR;
		if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"Read ipmax again = %d\n",ipmax);
		if(ipmax < 1) continue;
		if((ptr3=(CsoundParam**) GiveSpace((Size)(ipmax * sizeof(CsoundParam)))) == NULL)
			goto ERR;
		(*p_CsInstrument)[ins].paramlist = ptr3;
		(*p_CsInstrument)[ins].ipmax = ipmax;
		// BPPrintMessage(0,odInfo,"@@> ins = %d, ipmax = %d\n",ins,ipmax);
		for(ip = 0; ip < ipmax; ip++) {
			(*((*p_CsInstrument)[ins].paramlist))[ip].name = NULL;
			(*((*p_CsInstrument)[ins].paramlist))[ip].comment = NULL;
			ResetMoreParameter(ins,ip);
			}	
		for(ip = 0; ip < (*p_CsInstrument)[ins].ipmax; ip++) {
			if(ReadOne(FALSE,TRUE,FALSE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
			length = MyHandleLen(p_completeline);
			// if(strcmp(*p_completeline,"blurb2") == 0) strcpy(*p_completeline,"blurb"); test of duplicate names
			if(trace_load_csound_instruments) 
				BPPrintMessage(0,odInfo,"-> Name: \"%s\", instrument index = %d\n",*p_completeline,ins);
			if(length > 0) {
				if((ptr=(char**) GiveSpace((Size)((1L + length) * sizeof(char)))) == NULL) goto ERR;
				MystrcpyHandleToHandle(0,&ptr,p_completeline);
				(*((*p_CsInstrument)[ins].paramlist))[ip].name = ptr;
				paramnameindex = FixStringConstant(*p_completeline);
				if(paramnameindex >= 0) {
					for(j = 0; j < MAXPARAMS; j++) {
						ins2 = ParamNameIndexToInstrument[j];
					//	BPPrintMessage(0,odInfo,"@@@ paramnameindex = %d, j = %d, ins = %d, ins2 = %d\n",paramnameindex,j,ins,ins2);
						if(ins2 < 0) continue;
						if((paramnameindex == j) && (ins2 != ins)) {
							BPPrintMessage(0,odError,"=> Additional parameter « %s » was used by Csound instrument « %s ». We'll now attribute it to « %s ».\n",*p_completeline,(*((*pp_CsInstrumentName)[ins2])),(*((*pp_CsInstrumentName)[ins])));
							break;
							}
						}
					(*((*p_CsInstrument)[ins].paramlist))[ip].nameindex = paramnameindex;
					ParamNameIndexToInstrument[paramnameindex] = (*p_CsInstrumentIndex)[ins];
					MaxParameters++;
					paramindex = MaxParameters + IPANORAMIC;
					ParamNameIndexToParameter[paramnameindex] = paramindex;
					ParamIndexToIp[MaxParameters + IPANORAMIC] = ip;
					if(trace_load_csound_instruments) BPPrintMessage(0,odInfo,"@@@ ip = %d, paramnameindex = %d, paramindex = %d, MaxParameters = %d\n",ip,paramnameindex,paramindex,MaxParameters);
					}
				else BPPrintMessage(0,odError,"=> Error loading Csound instruments: the name of an additional parameter « %s » could not be attributed to Csound instrument « %s »\n",*p_completeline,(*((*pp_CsInstrumentName)[ins])));
				if(trace_load_csound_instruments) 
					BPPrintMessage(0,odInfo,"@@@ paramnameindex = %d for ip = %d\n",paramnameindex,ip);
				}
			else {
				BPPrintMessage(0,odError,"=> Error loading Csound instruments: the name of an additional parameter is missing\n");
				goto ERR;
				}
			if(ReadOne(FALSE,TRUE,FALSE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
			length = MyHandleLen(p_completeline);
			if((ptr=(char**) GiveSpace((Size)((1L + length) * sizeof(char)))) == NULL) goto ERR;
			if(length > 0) {
				Strip(*p_completeline);
				MystrcpyHandleToHandle(0,&ptr,p_completeline);
				(*((*p_CsInstrument)[ins].paramlist))[ip].comment = ptr;
				}
			else {
				MystrcpyStringToHandle(&ptr," ");
				(*((*p_CsInstrument)[ins].paramlist))[ip].comment = ptr;
				}
			if(trace_load_csound_instruments) 
				BPPrintMessage(0,odInfo, "This line: %s\n",*p_completeline);

			if(ReadInteger(csfile,&i,&pos) == MISSED) {
				BPPrintMessage(0,odError, "Missed the first integer of an additional parameter during LoadCsoundInstruments()\n");
				goto ERR;
				}
			(*((*p_CsInstrument)[ins].paramlist))[ip].startindex = i;
			if(trace_load_csound_instruments) 
				BPPrintMessage(0,odInfo,"@@@ startindex = %d\n",i);
			if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
			(*((*p_CsInstrument)[ins].paramlist))[ip].endindex = i;
			if(trace_load_csound_instruments) 
				BPPrintMessage(0,odInfo,"@@@ endindex = %d\n",i);
			if(iv > 12) {
				if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
				(*((*p_CsInstrument)[ins].paramlist))[ip].table = i;
				if(trace_load_csound_instruments) 
					BPPrintMessage(0,odInfo,"@@@ ip = %d, table = %d\n",ip,i);
				if(ReadFloat(csfile,&r,&pos) == MISSED) goto ERR;
				(*((*p_CsInstrument)[ins].paramlist))[ip].defaultvalue = r;
				if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
				(*((*p_CsInstrument)[ins].paramlist))[ip].GENtype = i;
				if(ReadInteger(csfile,&i,&pos) == MISSED) goto ERR;
				(*((*p_CsInstrument)[ins].paramlist))[ip].combinationtype = i;
				if(i == MULT && fabs(r) < 0.01) {
					(*((*p_CsInstrument)[ins].paramlist))[ip].defaultvalue = 1.;
					BPPrintMessage(0,odError,"=> In instrument %ld a default parameter value '%.3f' was replaced with '1' because its combination mode is multiplicative",(long)(*p_CsInstrumentIndex)[ins],r);
					}
				}
			else {
				(*((*p_CsInstrument)[ins].paramlist))[ip].table = -1;
				(*((*p_CsInstrument)[ins].paramlist))[ip].defaultvalue = 0.;
				(*((*p_CsInstrument)[ins].paramlist))[ip].GENtype = 7;
				(*((*p_CsInstrument)[ins].paramlist))[ip].combinationtype = ADD;
				}
			}
		}
	if(ins > 0) BPPrintMessage(0,odInfo,"%d Csound instrument(s) found\n",ins);
	else BPPrintMessage(0,odInfo,"No Csound instrument was found. The default one will be used.\n");
	// note 19 (real-time Csound)
	// 2026-11-16: the orchestra matters, since the instruments of this file must match the ones it defines
	if(strlen(CsoundOrchestraName) > 0 && strcmp(CsoundOrchestraName,"no file") != 0)
		BPPrintMessage(0,odInfo,"%s named in this file: %s\n",(strstr(CsoundOrchestraName,".scd") != NULL) ? "SuperCollider SynthDef file" : "Csound orchestra",CsoundOrchestraName);
	else BPPrintMessage(0,odInfo,"No Csound orchestra is named in this file\n");
	if(ReadOne(FALSE,FALSE,TRUE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto QUIT;
	result = OK;
	i_table = 0;
	if(Mystrcmp(p_line,"_begin tables") == 0) {
		while(TRUE) {
			if(ReadOne(FALSE,FALSE,TRUE,csfile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto QUIT;
			Strip(*p_line);
			if(strlen(*p_line) == 0) goto QUIT; // Required because 'pos' is not incremented when reading an empty line
			if(Mystrcmp(p_line,"_end tables") == 0) break;
			if(trace_load_csound_instruments) BPPrintMessage(0,odInfo, "table line = [%s]\n",*p_line);
			if(i_table >= MaxCsoundTables) {
				p_CsoundTables = (char****) IncreaseSpace((Handle)p_CsoundTables);
				MaxCsoundTables = (MyGetHandleSize((Handle)p_CsoundTables) / sizeof(char**));
				for(i = i_table; i < MaxCsoundTables; i++) (*p_CsoundTables)[i] = NULL;
				}
			length = MyHandleLen(p_completeline);
			if(length > 0) {
				if((ptr=(char**) GiveSpace((Size)((1L + length) * sizeof(char)))) == NULL) goto ERR;
				MystrcpyHandleToHandle(0,&ptr,p_completeline);
				(*p_CsoundTables)[i_table] = ptr;
				i_table++;
				}
			}
		}
	goto QUIT;

ERR:
	BPPrintMessage(0,odError,"=> Error reading Csound instruments file:  %s\n",FileName[wCsoundResources]);

QUIT:
	MyDisposeHandle((Handle*)&p_line);
	MyDisposeHandle((Handle*)&p_completeline);
	my_fclose(csfile);
	if(result == OK) {
		Created[wCsoundResources] = TRUE;
		LoadedCsoundInstruments = TRUE;
	/*	if(FALSE && NumberScales == 1) {
			BPPrintMessage(0,odInfo, "\nThis microtonal scale will be used for Csound scores in replacement of the equal-tempered 12-tone scale\nPitch will be adjusted to the diapason\n");
			DefaultScaleParam = -1;
			}
		else */
		DefaultScaleParam = -1; // Don't use scales until the _scale() instruction has been found
		}
	else {
		Created[wCsoundResources] = FALSE;
		BPPrintMessage(0,odError, "=> Error reading Csound instruments file:  %s\n", FileName[wCsoundResources]);
		EmergencyExit = TRUE;
		}
	if(iCsoundInstrument >= Jinstr) iCsoundInstrument = 0;
	// SetCsoundInstrument(iCsoundInstrument,-1);
	LoadOn--;
	return(result);
	}


int ReloadSettings(void) {
	int result;
	char pathname[MAXNAME];
	char* filecontents = NULL;
	if(strlen(LiveFolder) < 1) return MISSED;
	my_sprintf(pathname,"%s/_saved_settings",LiveFolder);
//	BPPrintMessage(1,odInfo,"pathname = %s\n",pathname);
	result = OpenAndReadFile((const char*) pathname,&filecontents);
	// BPPrintMessage(1,odInfo,"%s\n",filecontents);
	if(result != OK) return FALSE;
	if(remove(pathname) != 0) {
		perror("Error deleting file");
		BPPrintMessage(1,odError,"=> Cannot delete _saved_settings\n");
		}
	if(access(filecontents, F_OK) != 0) {
		if(strncmp(filecontents, "../", 3) == 0)
			filecontents[1] = '/';  // "../" → "./"
		}
	if(TraceLive) BPPrintMessage(1,odInfo,"👉 Loading settings: %s\n",filecontents);
	result = LoadSettings(filecontents,FALSE);
	free(filecontents);
	filecontents = NULL;
	return result;
	}

int LoadSettings(const char *filename, int startup) {
	int i,j,jmax,rep,result,iv,w,wmax,oldoutmidi,oldoutcsound,oldwritemidifile,intvalue,ch;
	FILE* sefile;
	float floatvalue;
	long pos,k;
	unsigned long kk;
	double x;
	char **p_line,**p_completeline;
	const char* string_value;

	result = OK;
	oldoutmidi = rtMIDI;
	p_line = p_completeline = NULL;
	if(startup) {
		// FIXME: set filename = location of a startup settings file and continue? We'll see later (BB)
		return OK;
		}
	else {
		// filename cannot be NULL or empty
		if(filename == NULL || filename[0] == '\0') {
			BPPrintMessage(0,odError,"=> Err. LoadSettings(): filename was NULL or empty\n");
			return MISSED;
			}
		}
	EndFadeOut = 2.; C4key = 60; A4freq = 440.;
	Quantize = TRUE;
	Quantization = 10L; // milliseconds
	UseBullet = TRUE;
	Code[7] = '.';
	MIDIfileType = 1;
	CsoundFileFormat = UNIX;
	StrikeAgainSettings = PedalReleaseDefault = TRUE;
	DeftVolume = DEFTVOLUME;
	VolumeController = VOLUMECONTROL;
	DeftVelocity = DEFTVELOCITY;
	DeftPanoramic = DEFTPANORAMIC;
	DeftPitchbendRange = 0;	// 2026-11-09: setting "DeftPitchbendRange" (cents), 0 = raw pitchbend values - added by Claude
	PanoramicController = PANORAMICCONTROL;
	SamplingRate = SAMPLINGRATE;
	DefaultBlockKey = 60;
	ShowObjectGraph = TRUE;
	ShowAllObjects = FALSE;
	ShowPianoRoll = FALSE;
	StartFromOne = FALSE; // 2026-11-26 Beats are numbered from 0 in the graphics unless the settings say otherwise
	Token = Oms = FALSE;
	UseBufferLimit = FALSE;
//	OutCsound = FALSE;
	CsoundTrace = FALSE;
// 	WriteMIDIfile = FALSE;
	NoConstraint = FALSE;
	AllTemplates = TRUE;
	ResetControllers = FALSE;
	FileSaveMode = ALLSAME;
	FileWriteMode = NOW;
	SplitLines = FALSE;
	ExpandExpressions = FALSE; // 2026-11-13
	WritePlayedNotes = FALSE; // 2026-12-29
	MaxOutputFileSize = DEFTMAXOUTPUTFILESIZE * 1000000LL; // 2026-11-13
	ProgNrFrom = 1;
	NotSaidKpress = TRUE;
	NeverResetWeights = FALSE;
	ResetFlags = FALSE;
	ResetWeights = FALSE;
	NeverResetWeights = FALSE;
	MinPeriod = 0;
	MaxConsoleTime = 0; // seconds (not used)
	strncpy(ParseMode,"ANAL",sizeof(ParseMode) - 1);
	ParseMode[sizeof(ParseMode) - 1] = '\0';

	if(OutCsound || Create_set) MIDIsetUpTime = 0;
	int old_livegrammar = LiveGrammar;
	int old_livesettings = LiveSettings;

   	char *json_data = read_file(filename);
	if(!json_data) {
		BPPrintMessage(0,odError,"=> Could not open settings file %s\n", filename);
		return MISSED;
		}
	cJSON *json = cJSON_Parse(json_data);
	if(!json) {
		BPPrintMessage(0,odError,"=> Could not parse JSON settings: %s\n",cJSON_GetErrorPtr());
		free(json_data);
		return MISSED;
		}
	cJSON *current_element = NULL;
	cJSON_ArrayForEach(current_element,json) {
		if(!cJSON_IsObject(current_element)) continue;
		const char *key = current_element->string; // Get the key name (e.g., "Quantization")
		if(key == NULL) continue;
		cJSON *value_field = cJSON_GetObjectItem(current_element,"value");
		if(value_field == NULL) {
			BPPrintMessage(0,odError, "=> Key: %s has no 'value' field\n",key);
			continue;
			}
		if(cJSON_IsString(value_field)) {
			string_value = cJSON_GetStringValue(value_field);
	//		BPPrintMessage(0, odInfo, "cJSON_IsString %s: %s\n", key, string_value);
			intvalue = atoi(string_value);
			floatvalue = strtof(string_value, NULL);
			}
		else if(cJSON_IsNumber(value_field)) {
			intvalue = cJSON_GetNumberValue(value_field);
			floatvalue = cJSON_GetNumberValue(value_field);
		//	BPPrintMessage(0, odInfo, "cJSON_IsNumber %s: %f\n", key, intvalue);
			}
		else {
			BPPrintMessage(0, odInfo, "%s: Unsupported 'value' type\n", key);
			continue;
			}
		if(strcmp(key,"Quantization") == 0) Quantization = (long) intvalue;
		else if(strcmp(key,"Quantize") == 0) Quantize = intvalue;
		else if(strcmp(key,"Time_res") == 0) Time_res = (long) intvalue;
		else if(strcmp(key,"MIDIsyncDelay") == 0) MIDIsyncDelay = intvalue;
		else if(strcmp(key,"Nature_of_time") == 0) Nature_of_time = intvalue;
		else if(strcmp(key,"Pclock") == 0) Pclock = (double) intvalue;
		else if(strcmp(key,"Qclock") == 0) Qclock = (double) intvalue;
		else if(strcmp(key,"Improvize") == 0) Improvize = intvalue;
		else if(strcmp(key,"MaxItemsProduce") == 0) MaxItemsProduce = intvalue;
		else if(strcmp(key,"MaxItemsGraphic") == 0) MaxItemsGraphic = intvalue;
		else if(strcmp(key,"UseEachSub") == 0) UseEachSub = intvalue;
		else if(strcmp(key,"AllItems") == 0) AllItems = intvalue;
		else if(strcmp(key,"DisplayProduce") == 0) DisplayProduce = intvalue;
		else if(strcmp(key,"StepProduce") == 0) StepProduce = intvalue;
		else if(strcmp(key,"TraceMicrotonality") == 0) TraceMicrotonality = intvalue;
		else if(strcmp(key,"TraceProduce") == 0) TraceProduce = intvalue;
		else if(strcmp(key,"TraceDetail") == 0) TraceDetail = intvalue;
		else if(strcmp(key,"AllTemplates") == 0) AllTemplates = intvalue;
		else if(strcmp(key,"PlanProduce") == 0) PlanProduce = intvalue;
		else if(strcmp(key,"DisplayItems") == 0) DisplayItems = intvalue;
		else if(strcmp(key,"ShowGraphic") == 0) ShowGraphic = intvalue;
		else if(strcmp(key,"ShowAllObjects") == 0) ShowAllObjects = intvalue;
		else if(strcmp(key,"AllowRandomize") == 0) AllowRandomize = intvalue;
		else if(strcmp(key,"DisplayTimeSet") == 0) DisplayTimeSet = intvalue;
		else if(strcmp(key,"StepTimeSet") == 0) StepTimeSet = intvalue;
		else if(strcmp(key,"TraceTimeSet") == 0) TraceTimeSet = intvalue;
		else if(strcmp(key,"TraceNoteOn") == 0) TraceNoteOn = intvalue;
		else if(strcmp(key,"CsoundTrace") == 0) CsoundTrace = intvalue;
		else if(strcmp(key,"ResetNotes") == 0) ResetNotes = intvalue;
		else if(strcmp(key,"ComputeWhilePlay") == 0) ComputeWhilePlay = intvalue;
		else if(strcmp(key,"AdvanceTime") == 0) AdvanceTime = 1000. * floatvalue; // Milliseconds
		else if(strcmp(key,"TraceMIDIinteraction") == 0) TraceMIDIinteraction = intvalue;
		else if(strcmp(key,"ResetWeights") == 0) ResetWeights = intvalue;
		else if(strcmp(key,"ResetFlags") == 0) ResetFlags = intvalue;
		else if(strcmp(key,"ResetControllers") == 0) ResetControllers = intvalue;
		else if(strcmp(key,"NoConstraint") == 0) NoConstraint = intvalue;
		else if(strcmp(key,"SplitTimeObjects") == 0) SplitTimeObjects = intvalue;
		else if(strcmp(key,"Split_|SplitVariables|") == 0) SplitVariables = intvalue;
		else if(strcmp(key,"SplitLines") == 0) SplitLines = intvalue;
		else if(strcmp(key,"ExpandExpressions") == 0) ExpandExpressions = intvalue; // 2026-11-13
		else if(strcmp(key,"WritePlayedNotes") == 0) WritePlayedNotes = intvalue; // 2026-12-29
		else if(strcmp(key,"MaxOutputFileSize") == 0) { // MB 2026-11-13
			if(intvalue < 1) intvalue = 1;
			MaxOutputFileSize = (long long) intvalue * 1000000LL;
			}
		else if(strcmp(key,"DeftBufferSize") == 0) DeftBufferSize = (long) intvalue;
		else if(strcmp(key,"MaxConsoleTime") == 0) MaxConsoleTime = (long) intvalue;
		else if(strcmp(key,"Seed") == 0) {
			unsigned newseed = (unsigned) (((long) intvalue) % 32768L);
			if(Seed > 0L)
				BPPrintMessage(1,odInfo,"👉 Seed for randomisation is forced to the value sent in the command line = %u\n",Seed);
			else Seed = newseed;
			}
		else if(strcmp(key,"NoteConvention") == 0) NoteConvention = intvalue;
		else if(strcmp(key,"GraphicScaleP") == 0) GraphicScaleP = intvalue;
		else if(strcmp(key,"GraphicScaleQ") == 0) GraphicScaleQ = intvalue;
		else if(strcmp(key,"EndFadeOut") == 0) EndFadeOut = floatvalue;
		else if(strcmp(key,"C4key") == 0) C4key = intvalue;
		else if(strcmp(key,"A4freq") == 0) A4freq = floatvalue;
		else if(strcmp(key,"StrikeAgainSettings") == 0) StrikeAgainSettings = intvalue;
		else if(strcmp(key,"PedalReleaseDefault") == 0) PedalReleaseDefault = intvalue;
		else if(strcmp(key,"DeftVolume") == 0) DeftVolume = intvalue;
		else if(strcmp(key,"VolumeController") == 0) VolumeController = intvalue;
		else if(strcmp(key,"DeftVelocity") == 0) DeftVelocity = intvalue;
		else if(strcmp(key,"DeftPanoramic") == 0) DeftPanoramic = intvalue;
		else if(strcmp(key,"DeftPitchbendRange") == 0) {	// 2026-11-09 - added by Claude
			DeftPitchbendRange = intvalue;
			if(DeftPitchbendRange < 0) DeftPitchbendRange = 0;
			}
		else if(strcmp(key,"PanoramicController") == 0) PanoramicController = intvalue;
		else if(strcmp(key,"SamplingRate") == 0) SamplingRate = intvalue;
		else if(strcmp(key,"StopPauseContinue") == 0) StopPauseContinue = intvalue;

		else if(strcmp(key,"TraceZouleb") == 0) TraceZouleb = intvalue;

		else if(strcmp(key,"DefaultBlockKey") == 0) DefaultBlockKey = intvalue;
		else if(strcmp(key,"B#_instead_of_C") == 0) NameChoice[0] = intvalue;
		else if(strcmp(key,"Db_instead_of_C#") == 0) NameChoice[1] = intvalue;
		else if(strcmp(key,"Eb_instead_of_D#") == 0) NameChoice[3] = intvalue;
		else if(strcmp(key,"Fb_instead_of_E") == 0) NameChoice[4] = intvalue;
		else if(strcmp(key,"E#_instead_of_F") == 0) NameChoice[5] = intvalue;
		else if(strcmp(key,"Gb_instead_of_F#") == 0) NameChoice[6] = intvalue;
		else if(strcmp(key,"Ab_instead_of_G#") == 0) NameChoice[8] = intvalue;
		else if(strcmp(key,"Bb_instead_of_A#") == 0) NameChoice[10] = intvalue;
		else if(strcmp(key,"Cb_instead_of_B") == 0) NameChoice[11] = intvalue;
		else if(strcmp(key,"ShowObjectGraph") == 0) ShowObjectGraph = intvalue;
		else if(strcmp(key,"ShowPianoRoll") == 0) ShowPianoRoll = intvalue;
		else if(strcmp(key,"StartFromOne") == 0) StartFromOne = intvalue; // 2026-11-26 Numbers of the beats in the graphics - by Claude
		else if(strcmp(key,"MinPeriod") == 0) MinPeriod = intvalue;
		else if(strcmp(key,"LiveGrammar") == 0) LiveGrammar = intvalue;
		else if(strcmp(key,"LiveSettings") == 0) LiveSettings = intvalue;
		else if(strcmp(key,"TraceLive") == 0) TraceLive = intvalue;
		else if(strcmp(key,"LearnFromWeights") == 0) LearnFromWeights = intvalue;
		else if(strcmp(key,"ParseMode") == 0) {
			strncpy(ParseMode,string_value,sizeof(ParseMode) - 1);
			ParseMode[sizeof(ParseMode) - 1] = '\0';
			}
		else if(strcmp(key,"UrlToPush") == 0 && !UrlToPushGiven) {
			strncpy(UrlToPush,string_value,sizeof(UrlToPush) - 1);
			UrlToPush[sizeof(UrlToPush) - 1] = '\0';
			BPPrintMessage(0,odInfo,"UrlToPush: %s\n",UrlToPush);
			}
		}
	if(TraceDetail && (Improvize || Analyzing)) {
		BPPrintMessage(1,odInfo,"Detailed trace is enabled (production or parsing)\n");
		}
	if(NoTracePath && ImagesFolder[0] == '\0') { // 2026-12-03 Images can also go to the folder of option --images
		ShowObjectGraph = ShowPianoRoll = ShowGraphic = FALSE;
		BPPrintMessage(0,odInfo,"No graphic due to the absence of a trace path\n");
		}
	if(DeftBufferSize < 100) DeftBufferSize = 1000;
	if(rtMIDI && !ComputeWhilePlay && (AdvanceTime <= 0.)) {
		AdvanceTime = 0.;
		ComputeWhilePlay = 1;
		BPPrintMessage(0,odInfo,"Compute while playing has been set to TRUE because Max advance time = 0\n");
		}
	BufferSize = DeftBufferSize;
	SetTempo();
	if(Seed > 0) {
		ResetRandom();
		}
	else {
		if(!PlaySelectionOn) BPPrintMessage(1,odInfo,"Not using a random seed: shuffling the cards\n");
		Randomize();
		}
	if((WriteMIDIfile || rtMIDI) && !MIDIcapture) BPPrintMessage(0,odInfo,"Time resolution = %ld ms as per settings\n",Time_res);
	if(rtMIDI && !ComputeWhilePlay) {
		BPPrintMessage(0,odInfo,"Compute while playing is off\n");
		if(AdvanceTime > 0.) BPPrintMessage(0,odInfo,"➡ Advance time limit = %.2f seconds\n",AdvanceTime / 1000.);
		else BPPrintMessage(0,odInfo,"➡ No advance time allowed\n");
		}
	if(rtMIDI && StopPauseContinue) {
		BPPrintMessage(0,odInfo,"Stop/Pause/Continue messages will control the performance\n");
		}
	if((LiveGrammar || LiveSettings) && !rtMIDI) {
		LiveGrammar = LiveSettings = FALSE;
		BPPrintMessage(0,odError,"=> Live coding is only possible in real-time MIDI  \n");
		}
	if(old_livegrammar != LiveGrammar) {
		if(LiveGrammar) BPPrintMessage(1,odInfo,"👉 Live coding: start following grammar(s)\n");
		else BPPrintMessage(1,odInfo,"👉 Live coding: stop following grammar(s)\n");
		}
	if(old_livesettings != LiveSettings) {
		if(LiveSettings) BPPrintMessage(1,odInfo,"👉 Live coding: start following settings\n");
		else BPPrintMessage(1,odInfo,"👉 Live coding: stop following settings\n");
		}
	for(ch=0; ch < MAXCHAN; ch++) {
		(*p_Oldvalue)[ch].volume = DeftVolume; // 2026-08-07
		(*p_Oldvalue)[ch].panoramic = DeftPanoramic; // 2026-08-07
		(*p_Oldvalue)[ch].pressure = 0;
		(*p_Oldvalue)[ch].pitchbend = DEFTPITCHBEND;
		(*p_Oldvalue)[ch].modulation = 0;
		}
	if(!Quantize) MaxDeltaTime = 20L;
	else MaxDeltaTime = 2 * Quantization;
	if(MaxItemsProduce < 1) MaxItemsProduce = 1;
	if(MaxItemsGraphic < 1) MaxItemsGraphic = 1;
	if(PlaySelectionOn) Improvize = FALSE;
	if(AllItems) Improvize = FALSE;
	if(ShowObjectGraph || ShowPianoRoll) ShowGraphic = TRUE;
//	if(OutBPdata) ShowGraphic = FALSE;
//	if(!ShowGraphic) ShowObjectGraph = ShowPianoRoll = FALSE;
	if(!MIDIcapture) {
		if(ShowPianoRoll) BPPrintMessage(0,odInfo,"Pianoroll graphics will be displayed\n");
		if(ShowObjectGraph) BPPrintMessage(0,odInfo,"Object graphics will be displayed\n");
		BPPrintMessage(0,odInfo,"Metronome will be %.3f beats/mn by default (as per settings)\n",(Qclock * 60.)/Pclock); 
		if(Nature_of_time == STRIATED) BPPrintMessage(0,odInfo,"Time is STRIATED according to the settings\n");
		else BPPrintMessage(0,odInfo,"Time is SMOOTH (no metronome)\n");
		}
	cJSON_Delete(json);
	free(json_data);
	return(result);
	}

int ExportPrototypeAsJson(FILE *sojson,int j,int iv,int midicodesize,MIDIcode **p_b,const char *this_score) {
	int i;
	char mode[MAXNAME];
	char Message[MAXLIN];

	if(sojson == NULL) return(OK);
	SaveStringAsJson(sojson,"Name","","Name",*((*p_Bol)[j]));
	SaveIntAsJson(sojson,"Id","","Identifier",j);
	thismode_type((*p_Type)[j],mode);
	SaveStringAsJson(sojson,"Type","enum","Object type",mode);
	SaveIntAsJson(sojson,"Resolution","ms","Resolution",(*p_Resolution)[j]);
	if((*p_DefaultChannel)[j] > 0)
		SaveIntAsJson(sojson,"DefaultChannel","","Default MIDI channel",(*p_DefaultChannel)[j]);
	else {
		thismode_channel((*p_DefaultChannel)[j],mode);
		SaveStringAsJson(sojson,"DefaultChannel","enum","Default MIDI channel",mode);
		}
	SaveLongAsJson(sojson,"Tref","ms","Tref",(*p_Tref)[j]);
	SaveIntAsJson(sojson,"Quan","ms","Quantization",(int)(*p_Quan)[j]);
	thismode_pivot((*p_PivType)[j],mode);
	SaveStringAsJson(sojson,"PivType","enum","Pivot type",mode);
 	if((*p_PivType)[j] == SETPIVOT) {
		thismode((*p_PivMode)[j],mode);
		SaveStringAsJson(sojson,"PivMode","enum","Pivot mode",mode);
		SaveFloatAsJson(sojson,"PivPos","ms or percent","Pivot position",(*p_PivPos)[j]);
		}
	thismode_rescale((*p_RescaleMode)[j],mode);
	SaveStringAsJson(sojson,"RescaleMode","enum","Rescale mode",mode);
	// SaveIntAsJson(sojson,"FixScale","boolean","Never rescale",(int)(*p_FixScale)[j]);
	if((*p_RescaleMode)[j] == OK_RESCALE) {
		SaveIntAsJson(sojson,"OkExpand","boolean","Expand",(int)(*p_OkExpand)[j]);
		SaveIntAsJson(sojson,"OkCompress","boolean","Compress",(int)(*p_OkCompress)[j]);
		}
	if((*p_RescaleMode)[j] == DILATION_RATIO) {
		SaveFloatAsJson(sojson,"AlphaMin","","Minimum ratio",(*p_AlphaMin)[j]);
		SaveFloatAsJson(sojson,"AlphaMax","","Maximum ratio",(*p_AlphaMax)[j]);
		}
//	SaveIntAsJson(sojson,"AlphaCtrl","boolean","Alpha control",(int)(*p_AlphaCtrl)[j]);
	if((*p_AlphaCtrl)[j]) {
		SaveIntAsJson(sojson,"AlphaCtrlNr","","Send ratio to controller number",(*p_AlphaCtrlNr)[j]);
		SaveIntAsJson(sojson,"AlphaCtrlChan","","Send ratio to controller channel",(*p_AlphaCtrlChan)[j]);
		}
	SaveIntAsJson(sojson,"OkTransp","boolean","Accept transposition",(*p_OkTransp)[j]);
	SaveIntAsJson(sojson,"OkArticul","boolean","Accept articulation",(*p_OkArticul)[j]);
	SaveIntAsJson(sojson,"OkVolume","boolean","Accept volume changes",(*p_OkVolume)[j]);
	SaveIntAsJson(sojson,"OkPan","boolean","Accept panoramic changes",(*p_OkPan)[j]);
	SaveIntAsJson(sojson,"OkMap","boolean","Accept key expand and mapping",(*p_OkMap)[j]);
	SaveIntAsJson(sojson,"OkVelocity","boolean","Accept velocity changes",(*p_OkVelocity)[j]);
	SaveIntAsJson(sojson,"OkRelocate","boolean","Relocate",(int)(*p_OkRelocate)[j]);
	if(!(*p_OkRelocate)[j]) {
		thismode((*p_DelayMode)[j],mode);
		SaveStringAsJson(sojson,"DelayMode","enum","Delay mode",mode);
		SaveLongAsJson(sojson,"MaxDelay","ms","Max delay",(*p_MaxDelay)[j]);
		thismode((*p_ForwardMode)[j],mode);
		SaveStringAsJson(sojson,"ForwardMode","enum","Forward mode",mode);
		SaveLongAsJson(sojson,"MaxForward","ms","Max forward",(*p_MaxForward)[j]);
		}
	SaveIntAsJson(sojson,"BreakTempo","boolean","Break tempo after this object (organum)",(int)(*p_BreakTempo)[j]);
	
	SaveIntAsJson(sojson,"ContBeg","boolean","Force continuity at the beginning",(int)(*p_ContBeg)[j]);
	if((*p_ContBeg)[j]) {
		thismode((*p_ContBegMode)[j],mode);
		if((*p_ContBegMode)[j] != IRRELEVANT) {
			SaveStringAsJson(sojson,"ContBegMode","enum","Max gap at beginning mode",mode);
			SaveLongAsJson(sojson,"MaxBegGap","ms","Max gap at beginning",(*p_MaxBegGap)[j]);
			}
		}
	SaveIntAsJson(sojson,"ContEnd","boolean","Force continuity at the end",(int)(*p_ContEnd)[j]);
	if((*p_ContEnd)[j]) {
		thismode((*p_ContEndMode)[j],mode);
		if((*p_ContEndMode)[j] != IRRELEVANT) {
			SaveStringAsJson(sojson,"ContEndMode","enum","Max gap at end mode",mode);
			SaveLongAsJson(sojson,"MaxEndGap","ms","Max gap at end (ms or percent)",(*p_MaxEndGap)[j]);
			}
		}
	SaveIntAsJson(sojson,"CoverBeg","boolean","Cover beginning",(int)(*p_CoverBeg)[j]);
	if((*p_CoverBeg)[j]) {
		thismode((*p_CoverBegMode)[j],mode);
		if((*p_CoverBegMode)[j] != IRRELEVANT) {
			SaveStringAsJson(sojson,"CoverBegMode","enum","Cover beginning mode",mode);
			SaveLongAsJson(sojson,"MaxCoverBeg","ms or percent","Max cover at beginning",(*p_MaxCoverBeg)[j]);
			}
		}
	SaveIntAsJson(sojson,"CoverEnd","boolean","Cover end",(int)(*p_CoverEnd)[j]);
	if((*p_CoverEnd)[j]) {
		thismode((*p_CoverEndMode)[j],mode);
		if((*p_CoverEndMode)[j] != IRRELEVANT) {
			SaveStringAsJson(sojson,"CoverEndMode","enum","Cover end mode",mode);
			SaveLongAsJson(sojson,"MaxCoverEnd","ms or percent","Max cover at end",(*p_MaxCoverEnd)[j]);
			}
		}
	SaveIntAsJson(sojson,"TruncBeg","boolean","Truncate beginning",(int)(*p_TruncBeg)[j]);
	if((*p_TruncBeg)[j] && (*p_MaxTruncBeg)[j] > 0) {
		thismode((*p_TruncBegMode)[j],mode);
		SaveStringAsJson(sojson,"TruncBegMode","enum","Truncate beginning mode",mode);
		SaveLongAsJson(sojson,"MaxTruncBeg","ms or percent","Max truncate beginning",(*p_MaxTruncBeg)[j]);
		}
	SaveIntAsJson(sojson,"TruncEnd","boolean","Truncate end",(int)(*p_TruncEnd)[j]);
	if((*p_TruncEnd)[j] && (*p_MaxTruncEnd)[j] > 0) {
		thismode((*p_TruncEndMode)[j],mode);
		SaveStringAsJson(sojson,"TruncEndMode","enum","Truncate end mode",mode);
		SaveLongAsJson(sojson,"MaxTruncEnd","ms or percent","Max truncate end",(*p_MaxTruncEnd)[j]);
		}
	thismode((*p_PreRollMode)[j],mode);
	SaveStringAsJson(sojson,"PreRollMode","enum","Preroll mode",mode);
	SaveFloatAsJson(sojson,"Preroll","ms or percent","Preroll value",(*p_PreRoll)[j]);
	thismode((*p_PostRollMode)[j],mode);
	SaveStringAsJson(sojson,"PostRollMode","enum","Postroll mode",mode);
	SaveFloatAsJson(sojson,"Postroll","ms or percent","Postroll value",(*p_PostRoll)[j]);
	thismode((*p_CyclicMode)[j],mode);
	SaveStringAsJson(sojson,"CyclicMode","enum","Cyclic mode",mode);
	if((*p_CyclicMode)[j] != IRRELEVANT) {
		SaveFloatAsJson(sojson,"CyclicAfter","ms or percent","Cyclic after",(*p_CyclicAfter)[j]);
		SaveIntAsJson(sojson,"ForceIntegerCycles","boolean","Force integer number of cycles",(*p_ForceIntegerCycles)[j]);
	//	SaveIntAsJson(sojson,"DiscardNoteOffs","boolean","Discard NoteOff's (cyclic play) except in last cycle (MIDI)",(*p_DiscardNoteOffs)[j]);
		}
	SaveIntAsJson(sojson,"Spoken","boolean","Spoken (apply prosody)",(*p_Spoken)[j]); // 2026-12-20 See Prosody.c
	switch((*p_StrikeAgain)[j]) {
		case 1:
			strcpy(mode,"ALWAYS");
			break;
		case 0:
			strcpy(mode,"NEVER");
			break;
		case -1:
			strcpy(mode,"DEFAULT");
			break;
		default:
			strcpy(mode,"UNKNOWN");
			break;
		}
	SaveStringAsJson(sojson,"StrikeAgain","enum","Strike again NoteOn's",mode);

	if((*p_CsoundInstrumentMode)[j] > 0)
		SaveIntAsJson(sojson,"CsoundInstr","","Csound instrument #",(*p_CsoundInstr)[j]);
	else {
		thismode_csound((*p_CsoundInstrumentMode)[j],mode); ;
		SaveStringAsJson(sojson,"CsoundInstrumentMode","enum","Csound instrument mode",mode);
		}
	SaveLongAsJson(sojson,"Tpict","ms","Tempo of MF2T code",(*p_Tpict)[j]);
	if((*pp_CsoundScoreText)[j] != NULL)
		SaveStringAsJson(sojson,"","","Csound score",this_score);
	else SaveStringAsJson(sojson,"","","Csound score","");
	SaveIntAsJson(sojson,"MIDIcodesize","","Size of MIDI code",midicodesize);
	if(p_b != NULL) {
		for(i=0; i < midicodesize; i++) {
			my_sprintf(Message,"byte_%d",(i + 1));
			SaveIntAsJson(sojson,"","",Message,(*p_b)[i].byte);
			my_sprintf(Message,"time_%d",(i + 1));
			SaveLongAsJson(sojson,"","",Message,(long)(*p_b)[i].time);
			}
		}
	return(OK);
	}

int LoadObjectPrototypes(int checkversion,int tryname) {
	// 2026-11-12 Sound-object prototypes files ("-so") are in JSON format. A file in the former format is still read, with a warning.
	char line[MAXLIN];
	char *json_data,*p;
	FILE *sofile;
	int result;

	// Check whether file is being saved
	my_sprintf(line,"%s_lock",FileName[iObjects]);
	sofile = my_fopen(0,line,"r");
	if(sofile != NULL) {
		my_fclose(sofile);
		BPPrintMessage(0,odError,"\n=> As the sound-object prototypes file was locked I waited for 3 seconds...\n");
		delay(3);
		}
	json_data = ReadWholeFile(FileName[iObjects]);
	if(json_data == NULL) return(LoadObjectPrototypesOldFormat(checkversion,tryname)); // Reports the error
	p = json_data;
	if((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3; // UTF-8 byte order mark
	while(isspace((unsigned char)(*p))) p++;
	if(*p != '{') {
		free(json_data);
		BPPrintMessage(0,odError,"=> Sound-object prototypes file « %s » is in the old format. It will be converted to JSON when it is opened in the PHP interface\n",FileName[iObjects]);
		return(LoadObjectPrototypesOldFormat(checkversion,tryname));
		}
	result = LoadObjectPrototypesJSON(p);
	free(json_data);
	return(result);
	}


static FILE *OpenPrototypesExport(char *json_path,size_t size) {
	// When EventListOn, prototypes are also exported to "proto-NAME.json" in OutputDir, see ExportPrototypeAsJson()
	FILE *sojson;

	sojson = NULL;
	json_path[0] = '\0';
	if(!EventListOn) return(NULL);
	const char *path  = FileName[iObjects];
	const char *slash = strrchr(path, '/');
	const char *backslash = strrchr(path, '\\');
	const char *separator;
	const char *basename;
	int length;

	// Select the last path separator, whether '/' or '\'
	if(slash == NULL) separator = backslash;
	else if(backslash == NULL) separator = slash;
	else separator = (slash > backslash) ? slash : backslash;
	basename = (separator != NULL) ? separator + 1 : path;

	if(strncmp(basename, "-so.",4) == 0) {
		// Keep the directory, remove "-so.", and add "proto-" + ".json"
		length = snprintf(json_path,size,"%sproto-%s.json", OutputDir, basename + 4);
		if(length < 0 || (size_t)length >= size) {
			BPPrintMessage(0, odError,"=> JSON file path is too long: %s\n", path);
			sojson = NULL;
			}
		else sojson = fopen(json_path,"w");
		}
	if(sojson == NULL) {
		int saved_errno = errno;
		BPPrintMessage(0, odError,"=> Cannot create JSON file of prototypes \"%s\": %s\n",json_path, strerror(saved_errno));
		}
	else {
		fprintf(sojson,"{\n\"header\": \"Bol Processor sound-object prototypes\",\n");
		fprintf(sojson,"\"Prototypes\": [\n");
		BPPrintMessage(1,odInfo,"👉 Creating json file of prototypes: %s\n",json_path);
		}
	return(sojson);
	}


static void ClosePrototypesExport(FILE *sojson,const char *json_path) {
	if(sojson == NULL) return;
	fprintf(sojson,"\n  ]\n}\n");
	fclose(sojson);
	BPPrintMessage(1,odInfo,"Closing file: %s\n",json_path);
	if(chmod(json_path, 0664) != 0)
		BPPrintMessage(0, odError,"=> Cannot change permissions of %s: %s\n",json_path,strerror(errno));
	}


static int SoJsonEnum(cJSON *object,const char *key,const char *names[],const int values[],int n,int *p_x) {
	// Sets *p_x to the value of 'key', given as one of 'names' or as a number, and returns OK.
	// Otherwise *p_x is unchanged and MISSED is returned.
	cJSON *value;
	char *end;
	long x;
	int i;

	value = CsJsonValue(object,key);
	if(cJSON_IsNumber(value)) {
		(*p_x) = (int) value->valuedouble;
		return(OK);
		}
	if(!cJSON_IsString(value)) return(MISSED);
	for(i = 0; i < n; i++) {
		if(strcmp(value->valuestring,names[i]) == 0) {
			(*p_x) = values[i];
			return(OK);
			}
		}
	x = strtol(value->valuestring,&end,10);
	if(end != value->valuestring && (*end) == '\0') {
		(*p_x) = (int) x;
		return(OK);
		}
	BPPrintMessage(0,odError,"=> Unknown value ‘%s’ of ‘%s’ in sound-object prototypes file\n",value->valuestring,key);
	return(MISSED);
	}

static const char *SoTypeNames[] = {"SILENT","MIDI_TYPE","CSOUND_TYPE","MIDI_CSOUND_TYPE"};
static const int SoTypeValues[] = {0,MIDI_TYPE,CSOUND_TYPE,MIDI_CSOUND_TYPE};
static const char *SoChannelNames[] = {"GLOBAL_CH","LOCAL_CH"};
static const int SoChannelValues[] = {GLOBAL_CH,LOCAL_CH};
static const char *SoModeNames[] = {"PERCENT","FIXVALUE","IRRELEVANT"};
static const int SoModeValues[] = {PERCENT,FIXVALUE,IRRELEVANT};
static const char *SoPivotNames[] = {"PIVBEG","PIVEND","PIVBEGON","PIVENDOFF","PIVMIDDLE","PIVMIDDLEONOFF","SETPIVOT"};
static const int SoPivotValues[] = {PIVBEG,PIVEND,PIVBEGON,PIVENDOFF,PIVMIDDLE,PIVMIDDLEONOFF,SETPIVOT};
static const char *SoRescaleNames[] = {"OK_RESCALE","NEVER_RESCALE","DILATION_RATIO"};
static const int SoRescaleValues[] = {OK_RESCALE,NEVER_RESCALE,DILATION_RATIO};
static const char *SoStrikeNames[] = {"ALWAYS","NEVER","DEFAULT"};
static const int SoStrikeValues[] = {1,0,-1};
static const char *SoCsoundNames[] = {"LOCAL_CS","GLOBAL_CS"};
static const int SoCsoundValues[] = {LOCAL_CS,GLOBAL_CS};

// Values that are not found get the default values of so_prototype_fields() (_basic_tasks.php), which are also those of new prototypes
#define SO_JSON_NUMBER(key,target,type,deft) target = (type) ((CsJsonNumber(prototype,key,&x) == OK) ? x : (deft))
#define SO_JSON_ENUM(key,names,values,target,deft) \
	if(SoJsonEnum(prototype,key,names,values,(int)(sizeof(values) / sizeof(int)),&s) != OK) s = (deft); \
	target = s
// Modes and rescale modes equal to -2 are fixed as in LoadObjectPrototypesOldFormat()
#define SO_JSON_MODE(key,target,deft) \
	if(SoJsonEnum(prototype,key,SoModeNames,SoModeValues,3,&s) != OK) s = (deft); \
	if(s == -2) s = 1; \
	target = s

int LoadObjectPrototypesJSON(const char *json_text) {
	// Reads a sound-object prototypes file in JSON format. Values are found by their "key".
	// As in the export by ExportPrototypeAsJson(), "Prototypes", "Csound score", "byte_N", "time_N" and "Comment" have no key.
	// The steps are those of LoadObjectPrototypesOldFormat(). Called by LoadObjectPrototypes()
	char **p_name,**ptr;
	char json_path[MAXNAME],label[MAXNAME];
	const char *score,*name;
	MIDIcode **p_b;
	int i,j,jj,s,maxsounds,oldjbol,newbols,longerCsound,result,rep,first;
	long imax;
	double x,byte,time;
	Handle h;
	FILE *sojson;
	cJSON *json,*prototypes,*prototype,*item,*item2;

	if((rep=CompileAlphabet()) != OK) return rep;
	ObjectMode = ObjectTry = TRUE;

	json = NULL;
	p_name = NULL;
	p_b = NULL;
	j = -1;
	sojson = OpenPrototypesExport(json_path,sizeof(json_path));
	rep = MISSED;
	CompiledCsObjects = 0;
	newbols = FALSE;
	LoadOn++;

	json = cJSON_Parse(json_text);
	if(json == NULL) {
		BPPrintMessage(0,odError,"=> Could not parse JSON in sound-object prototypes file %s, near: %.40s\n",FileName[iObjects],cJSON_GetErrorPtr());
		goto SORTIR;
		}
	if(CsJsonNumber(json,"PrototypeTickKey",&x) == OK) PrototypeTickKey = (int) x;
	if(CsJsonNumber(json,"PrototypeTickChannel",&x) == OK) PrototypeTickChannel = (int) x;
	if(CsJsonNumber(json,"PrototypeTickVelocity",&x) == OK) PrototypeTickVelocity = (int) x;
	name = CsJsonString(json,"CsoundInstrumentsFile");
	if(name != NULL && strlen(name) > 5) {
		// The name contains the path (csound_resources)
		CsoundResourcePath(name);
		BPPrintMessage(0,odInfo, "Trying to load Csound instruments: %s\n", FileName[wCsoundResources]);
		if((result = LoadCsoundInstruments(0,1)) != OK) {
			rep = result;
			goto SORTIR;
			}
		}
	prototypes = cJSON_GetObjectItemCaseSensitive(json,"Prototypes");
	if(prototypes != NULL && !cJSON_IsArray(prototypes)) {
		BPPrintMessage(0,odError,"=> The list of sound-object prototypes should be an array\n");
		goto SORTIR;
		}
	maxsounds = cJSON_GetArraySize(prototypes); // 0 if prototypes is NULL
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "maxsounds = %d Jbol = %d\n",maxsounds,Jbol);
	oldjbol = Jbol;
	Jbol += maxsounds;
	if(ResizeObjectSpace(YES,Jbol + Jpatt,0) != OK) goto ERR;
	Jbol = oldjbol; newbols = TRUE;
	NumberTables = 0;
	rep = OK;
	first = TRUE;

	cJSON_ArrayForEach(prototype,prototypes) {
		PleaseWait(); j = -1;
		name = CsJsonString(prototype,"Name");
		if(name == NULL || name[0] == '\0') {
			BPPrintMessage(0,odError,"=> A sound-object prototype without a name has been ignored\n");
			continue;
			}
		if(CsStringToHandle(&p_name,name) != OK) goto ERR;
		oldjbol = Jbol;
		if(Jbol == 0) {
			Jbol = 2;
			BPPrintMessage(0,odError,"=> Warning: probable error in CreateBol()\n");
			GetAlphabetSpace();
			}
		if((jj=CreateBol(0,0,p_name,0,0,BOL)) < 0) goto ERR;
		if(jj >= Jbol) {
			BPPrintMessage(0,odError,"=> Err. LoadObjectPrototypesJSON(). jj >= Jbol");
			goto ERR;
			}
		j = jj;
		if(trace_load_prototypes)
			BPPrintMessage(0,odInfo, "Trying to create sound-object for j = %d named %s\n",j,*p_name);
		if(sojson != NULL) {
			if(!first) fprintf(sojson,",\n");
			first = FALSE;
			fprintf(sojson,"  {\n");
			}
		if(Jbol > oldjbol) {
			Jbol = oldjbol;
			BPPrintMessage(0,odInfo,"This sound-object has not been created because it is not in the alphabet: « %s » (%d)\n",*p_name,j);
			}

		(*p_CsoundSize)[j] = (*p_MIDIsize)[j] = ZERO;
		(*p_SilentObject)[j] = FALSE;
		(*p_Dur)[j] = ZERO;
		SO_JSON_ENUM("Type",SoTypeNames,SoTypeValues,(*p_Type)[j],MIDI_TYPE);
		SO_JSON_NUMBER("Resolution",(*p_Resolution)[j],int,1);
		SO_JSON_ENUM("DefaultChannel",SoChannelNames,SoChannelValues,(*p_DefaultChannel)[j],LOCAL_CH);
		SO_JSON_NUMBER("Tref",(*p_Tref)[j],long,1000);
		SO_JSON_NUMBER("Quan",(*p_Quan)[j],double,10.);
		SO_JSON_ENUM("PivType",SoPivotNames,SoPivotValues,(*p_PivType)[j],PIVBEG);
		SO_JSON_NUMBER("FixScale",(*p_FixScale)[j],int,0);
		SO_JSON_NUMBER("OkExpand",(*p_OkExpand)[j],int,1);
		SO_JSON_NUMBER("OkCompress",(*p_OkCompress)[j],int,1);
		SO_JSON_NUMBER("OkRelocate",(*p_OkRelocate)[j],int,1);
		SO_JSON_NUMBER("BreakTempo",(*p_BreakTempo)[j],int,1);
		SO_JSON_NUMBER("ContBeg",(*p_ContBeg)[j],int,0);
		SO_JSON_NUMBER("ContEnd",(*p_ContEnd)[j],int,0);
		SO_JSON_NUMBER("CoverBeg",(*p_CoverBeg)[j],int,1);
		SO_JSON_NUMBER("CoverEnd",(*p_CoverEnd)[j],int,1);
		SO_JSON_NUMBER("TruncBeg",(*p_TruncBeg)[j],int,1);
		SO_JSON_NUMBER("TruncEnd",(*p_TruncEnd)[j],int,1);
		SO_JSON_NUMBER("AlphaCtrl",(*p_AlphaCtrl)[j],int,0);
		if(SoJsonEnum(prototype,"RescaleMode",SoRescaleNames,SoRescaleValues,3,&s) != OK) s = OK_RESCALE;
		if(s == -2) s = 1; // Fixing old bug
		(*p_RescaleMode)[j] = s;
		if((*p_RescaleMode)[j] == NEVER_RESCALE) (*p_FixScale)[j] = TRUE;
		if(trace_load_prototypes) BPPrintMessage(0,odInfo,"RescaleMode = %d\n",(*p_RescaleMode)[j]);
		SO_JSON_NUMBER("AlphaMin",(*p_AlphaMin)[j],double,0.);
		SO_JSON_NUMBER("AlphaMax",(*p_AlphaMax)[j],double,0.);
		SO_JSON_MODE("DelayMode",(*p_DelayMode)[j],IRRELEVANT);
		SO_JSON_NUMBER("MaxDelay",(*p_MaxDelay)[j],long,0);
		SO_JSON_MODE("ForwardMode",(*p_ForwardMode)[j],IRRELEVANT);
		SO_JSON_NUMBER("MaxForward",(*p_MaxForward)[j],long,0);
		SO_JSON_MODE("ContBegMode",(*p_ContBegMode)[j],IRRELEVANT);
		SO_JSON_NUMBER("MaxBegGap",(*p_MaxBegGap)[j],long,0);
		SO_JSON_MODE("ContEndMode",(*p_ContEndMode)[j],IRRELEVANT);
		SO_JSON_NUMBER("MaxEndGap",(*p_MaxEndGap)[j],long,0);
		SO_JSON_MODE("CoverBegMode",(*p_CoverBegMode)[j],PERCENT);
		SO_JSON_NUMBER("MaxCoverBeg",(*p_MaxCoverBeg)[j],long,100);
		SO_JSON_MODE("CoverEndMode",(*p_CoverEndMode)[j],IRRELEVANT);
		SO_JSON_NUMBER("MaxCoverEnd",(*p_MaxCoverEnd)[j],long,100);
		SO_JSON_MODE("TruncBegMode",(*p_TruncBegMode)[j],IRRELEVANT);
		SO_JSON_NUMBER("MaxTruncBeg",(*p_MaxTruncBeg)[j],long,0);
		SO_JSON_MODE("TruncEndMode",(*p_TruncEndMode)[j],IRRELEVANT);
		SO_JSON_NUMBER("MaxTruncEnd",(*p_MaxTruncEnd)[j],long,0);
		SO_JSON_MODE("PivMode",(*p_PivMode)[j],FIXVALUE);
		SO_JSON_NUMBER("PivPos",(*p_PivPos)[j],float,0.);
		if(trace_load_prototypes)
			BPPrintMessage(0,odInfo,"PivPos[%d] = %.2f\n",j,(*p_PivPos)[j]);
		SO_JSON_NUMBER("AlphaCtrlNr",(*p_AlphaCtrlNr)[j],int,-1);
		SO_JSON_NUMBER("AlphaCtrlChan",(*p_AlphaCtrlChan)[j],int,0);
		SO_JSON_NUMBER("OkTransp",(*p_OkTransp)[j],int,1);
		SO_JSON_NUMBER("OkArticul",(*p_OkArticul)[j],int,1);
		SO_JSON_NUMBER("OkVolume",(*p_OkVolume)[j],int,1);
		SO_JSON_NUMBER("OkPan",(*p_OkPan)[j],int,1);
		SO_JSON_NUMBER("OkMap",(*p_OkMap)[j],int,1);
		SO_JSON_NUMBER("OkVelocity",(*p_OkVelocity)[j],int,1);
		SO_JSON_NUMBER("Preroll",(*p_PreRoll)[j],long,0);
		SO_JSON_NUMBER("Postroll",(*p_PostRoll)[j],long,0);
		SO_JSON_MODE("PreRollMode",(*p_PreRollMode)[j],FIXVALUE); // Currently, PreRollMode is always FIXVALUE
		SO_JSON_MODE("PostRollMode",(*p_PostRollMode)[j],FIXVALUE); // Currently, PostRollMode is always FIXVALUE
		SO_JSON_MODE("CyclicMode",(*p_CyclicMode)[j],IRRELEVANT);
		SO_JSON_NUMBER("CyclicAfter",(*p_CyclicAfter)[j],float,0.);
		SO_JSON_NUMBER("ForceIntegerCycles",(*p_ForceIntegerCycles)[j],int,0);
		SO_JSON_NUMBER("Spoken",(*p_Spoken)[j],int,0); // 2026-12-20 Prosody of spoken objects, see Prosody.c - by Claude
		SO_JSON_ENUM("StrikeAgain",SoStrikeNames,SoStrikeValues,(*p_StrikeAgain)[j],-1);
		// The export only gives the instrument when one is specified
		if(SoJsonEnum(prototype,"CsoundInstrumentMode",SoCsoundNames,SoCsoundValues,2,&s) != OK)
			s = (CsJsonValue(prototype,"CsoundInstr") != NULL) ? 1 : LOCAL_CS;
		(*p_CsoundInstrumentMode)[j] = s;
		SO_JSON_NUMBER("CsoundInstr",(*p_CsoundInstr)[j],int,-1);
		SO_JSON_NUMBER("Tpict",(*p_Tpict)[j],long,0);

		(*pp_CsoundTime)[j] = NULL;
		(*p_CompiledCsoundScore)[j] = 0;
		(*pp_CsoundScore)[j] = NULL;
		(*pp_CsoundScoreText)[j] = NULL;

		// Csound score, as text "<HTML>line<BR>line<BR></HTML>"
		item = cJSON_GetObjectItemCaseSensitive(prototype,"Csound score");
		score = cJSON_IsString(item) ? item->valuestring : "";
		if(trace_load_prototypes) BPPrintMessage(0,odInfo, "Csound score = %s\n",score);
		ptr = NULL;
		if(CsStringToHandle(&ptr,score) != OK) goto ERR;
		(*pp_CsoundScoreText)[j] = ptr;
		CompileObjectScore(j,&longerCsound);
		if(trace_load_prototypes) BPPrintMessage(0,odInfo,"Compiled Csound score\n");

		// MIDI codes
		s = 0;
		if(CsJsonNumber(prototype,"MIDIcodesize",&x) == OK) s = (int) x;
		if(trace_load_prototypes) BPPrintMessage(0,odInfo, "Size of MIDI code = %d\n",s);
		imax = s;
		p_b = NULL;
		(*p_PasteDone)[j] = FALSE;
		(*p_MIDIsize)[j] = (*p_Ifrom)[j] = ZERO;
		(*pp_MIDIcode)[j] = NULL;
		(*p_SilentObject)[j] = FALSE;
		if(imax > 0) {
			if((p_b = (MIDIcode**) GiveSpace((Size)sizeof(MIDIcode)*(imax+1))) == NULL) goto ERR;
			}
		if((*p_CsoundSize)[j] == 0) (*p_Dur)[j] = ZERO;
		if(imax > 0) {
			for(i=0; i < imax; i++) {
				my_sprintf(label,"byte_%d",(i + 1));
				item = cJSON_GetObjectItemCaseSensitive(prototype,label);
				my_sprintf(label,"time_%d",(i + 1));
				item2 = cJSON_GetObjectItemCaseSensitive(prototype,label);
				if(!cJSON_IsNumber(item) || !cJSON_IsNumber(item2)) {
					BPPrintMessage(0,odError,"=> MIDI code #%d is missing\n",(i + 1));
					goto ERR;
					}
				byte = item->valuedouble;
				time = item2->valuedouble;
				(*p_b)[i].byte = (int) byte;
				(*p_b)[i].time = (Milliseconds) time;
				}
			if(trace_load_prototypes) BPPrintMessage(0,odInfo, "imax = %ld\n",imax);
			if(MIDItoPrototype(FALSE,FALSE,j,p_b,imax) != OK) goto ERR;
			}
		if(CheckConsistency(j,TRUE) != OK) {
			BPPrintMessage(0,odError,"=> Inconsistency found in '%s'\n",*((*p_Bol)[j]));
			goto ERR;
			}
		if(trace_load_prototypes)
			BPPrintMessage(0,odInfo, "CheckConsistency is OK for j = %d\n",j);

		if(ExportPrototypeAsJson(sojson,j,0,(int)imax,p_b,score) != OK) goto ERR;
		if(p_b != NULL && MyDisposeHandle((Handle*)&p_b) != OK) goto ERR;

		// Comment
		item = cJSON_GetObjectItemCaseSensitive(prototype,"Comment");
		name = cJSON_IsString(item) ? item->valuestring : "";
		s = strlen(name);
		if(s > MAXFIELDCONTENT) s = MAXFIELDCONTENT;
		if((h = (Handle) GiveSpace((Size)(1+s) * sizeof(char))) == NULL) goto ERR;
		(*pp_Comment)[j] = (char**) h;
		strncpy((*((*pp_Comment)[j])),name,s);
		(*((*pp_Comment)[j]))[s] = '\0';
		if(sojson != NULL) {
			fputs("    \"Comment\": ", sojson);
			WriteJsonString(sojson,(*((*pp_Comment)[j])));
			fprintf(sojson,"\n  }");
			}
		if(trace_load_prototypes) BPPrintMessage(0,odInfo,"Comment for %d = %s\n\n",j,(*((*pp_Comment)[j])));
		}
	goto SORTIR;

	ERR:
	if(p_b != NULL) MyDisposeHandle((Handle*)&p_b);
	if(j > 1 && j < Jbol && (*p_Tref)[j] == ZERO) ResetPrototype(j);
	if(CheckEmergency() == OK) {
		BPPrintMessage(0,odInfo,"The sound-object file may be incomplete or in some unknown format. ");
		if(j > 1 && j < Jbol) {
			BPPrintMessage(0,odError,"An error occured while reading « %s »\n",*((*p_Bol)[j]));
			}
		else BPPrintMessage(0,odError,"Probably you created a new sound-object which is still empty\n");
		}
	else rep = ABORT;

	SORTIR:
	LoadOn--;
	MyDisposeHandle((Handle*)&p_name);
	cJSON_Delete(json);
	ClosePrototypesExport(sojson,json_path);
	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed end LoadObjectPrototypesJSON = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);
	if(rep == OK) {
		if(newbols) ResizeObjectSpace(NO,Jbol + Jpatt,0);
		}
	CompiledCsObjects = TRUE;
	PrototypesLoaded = TRUE;
	return(rep);
	}


int LoadObjectPrototypesOldFormat(int checkversion,int tryname) {
	char c,date[80],*newp,*name_of_file = NULL, *final_name = NULL;
	MIDIcode **p_b;
	char **p_line,**p_completeline,line[MAXLIN],line2[MAXLIN],this_score[MAXSCORELENGTH];
	char json_path[MAXNAME];
	int i,iv,j,jj,co,rep,okt1,diff,stop,maxsounds,s,objecttype,oldjbol,notsaid,
		pivbeg,pivend,pivbegon,pivendoff,pivmiddle,pivmiddleonoff,pivspec,newbols,okrescale,
		compilemem,newinstruments,type,dirtymem,longerCsound,result,first;
	long t,t1,t2,tm,d,kres;
	long pos,imax;
	long k,kk;
	double r;
	short refnum,refnum2;
	Handle h,ptr;
	FILE *sofile, *sojson;
	sojson = NULL;

	/* snprintf(label,sizeof label,"%s",*((*Scale)[i_scale].label));
	char scale_path[1024];
	snprintf(json_path,sizeof json_path,"%s%s.scl",OutputDir,label);
	int n = snprintf(scale_path, sizeof scale_path,"%s%s.scl",OutputDir,label);
	if(n < 0 || (size_t)n >= sizeof scale_path) {
		BPPrintMessage(0,odError,"=> Scale file path is too long\n");
		return(MISSED);
		} */

	if((rep=CompileAlphabet()) != OK) return rep;
	ObjectMode = ObjectTry = TRUE;

	sojson = OpenPrototypesExport(json_path,sizeof(json_path));
	rep = MISSED;
	newinstruments = CompiledCsObjects = 0;
	pos = 0L;
	line2[0] = '\0';
	p_line = p_completeline = NULL;

	LoadOn++;

	j = -1;
	sofile = my_fopen(1,FileName[iObjects],"r");
	if(sofile == NULL) {
		BPPrintMessage(0,odError,"=> Could not open prototypes file %s\n",FileName[iObjects]);
		LoadOn--;
		ClosePrototypesExport(sojson,json_path);
		return ABORT;
		}

	if(ReadOne(FALSE,FALSE,FALSE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "Line = %s\n",*p_line);
	if(CheckVersion(&iv,p_line,FileName[iObjects]) != OK) goto ERR;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "Version = %d\n",iv);

	if(iv > 2) {
		if(ReadOne(FALSE,TRUE,FALSE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
		}
	newbols = FALSE;

	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	PrototypeTickKey = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	PrototypeTickChannel = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	PrototypeTickVelocity = s;
	fseek(sofile,pos,SEEK_SET);
	if(fgets(line2,sizeof(line2),sofile) != NULL) { // Necessary to read a line that might be empty
		pos = ftell(sofile);
		remove_carriage_returns(line2);
		}
	else {
		BPPrintMessage(0,odError,"=> Error reading line2 in LoadObjectPrototypes()\n");
		goto ERR;
		}
	remove_trailing_newline(line2);
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "Line (empty?) = [%s]\n",line2);
	if(strlen(line2) > 5) { // Fixed by BB 2022-02-18
		// Note that line2 contains the path (csound_resources)
		CsoundResourcePath(line2);
		BPPrintMessage(0,odInfo, "Trying to load Csound instruments: %s\n", FileName[wCsoundResources]);
		if((result = LoadCsoundInstruments(0,1)) != OK) return(result);
		}
MAXSOUNDS:
	if(ReadInteger(sofile,&s,&pos) == MISSED) {
		BPPrintMessage(0,odError, "Missed the first integer in LoadObjectPrototypes()\n");
		goto ERR;
		}
	maxsounds = s;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "maxsounds = %d Jbol = %d\n",s,Jbol);
	oldjbol = Jbol;
	Jbol += maxsounds;
	if(ResizeObjectSpace(YES,Jbol + Jpatt,0) != OK) goto ERR;
	Jbol = oldjbol; newbols = TRUE;
	NumberTables = 0;
	rep = notsaid = OK;
	first = TRUE;

	// Be careful: the following loop will read data forever if the file
	// was not properly closed...

NEXTBOL:
	PleaseWait(); j = -1;
	if(ReadOne(FALSE,TRUE,TRUE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) {
		my_sprintf(Message,"Unexpected end of '%s' file...  May be old version?",
			FileName[iObjects]);
		BPPrintMessage(0,odInfo,Message);
		goto ERR;
		}
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "line = %s\n",*p_line);

	if(p_completeline == NULL) {
		BPPrintMessage(0,odError,"=> Err. LoadObjectPrototypes(). p_completeline == NULL");
		goto SORTIR;
		}
	if(MyHandleLen(p_completeline) < 1) goto SORTIR;
	if(Mystrcmp(p_completeline,"DATA:") == 0) {
		if(ReadOne(FALSE,TRUE,TRUE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
		if((*p_completeline)[0] == '\0')
			MystrcpyStringToHandle(&p_completeline,"[Comment on prototype file]");
		MystrcpyHandleToString(MAXFIELDCONTENT,0,line,p_completeline);
		if(trace_load_prototypes) BPPrintMessage(0,odInfo, "General comment = %s\n",line);
		goto SORTIR;
		}
	if(Mystrcmp(p_completeline,"_endSoundObjectFile_") == 0) goto SORTIR;
	if((iv > 3) && (Mystrcmp(p_completeline,"TABLES:") == 0)) {
		if(ReadInteger(sofile,&s,&pos) == MISSED) goto SORTIR;
		if(s > 0 && 0) {
			NumberTables = s;
			for(i=1; i <= s; i++) {
				// Read table
				}
			}
		goto SORTIR;
		}
	if(iv > 4 && newbols) {
		oldjbol = Jbol;
		if(Jbol == 0) {
			Jbol = 2;
			BPPrintMessage(0,odError,"=> Warning: probable error in CreateBol()\n");
			GetAlphabetSpace();
			}
		if((jj=CreateBol(0,0,p_completeline,0,0,BOL)) < 0) goto ERR;
		if(jj >= Jbol) {
			BPPrintMessage(0,odError,"=> Err. LoadObjectPrototypes(). jj >= Jbol");
			goto ERR;
			}
		j = jj;
		if(trace_load_prototypes) 
			BPPrintMessage(0,odInfo, "Trying to create sound-object for j = %d named %s\n",j,*p_completeline);
		if(sojson != NULL) {
			if(!first) fprintf(sojson,",\n");
			first = FALSE;
			fprintf(sojson,"  {\n");
			}
		if(Jbol > oldjbol) {
			Jbol = oldjbol;
			BPPrintMessage(0,odInfo,"This sound-object has not been created because it is not in the alphabet: « %s » (%d)\n",*p_completeline,j);
			}
		}
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "Final Jbol = %d\n",Jbol);

	(*p_CsoundSize)[j] = (*p_MIDIsize)[j] = ZERO;
	(*p_SilentObject)[j] = FALSE;
	(*p_Dur)[j] = ZERO; // 2025-10-28
	if(ReadInteger(sofile,&objecttype,&pos) == MISSED) goto ERR;
	if(trace_load_prototypes) 
		BPPrintMessage(0,odInfo, "object type [%d] = %d\n",j,objecttype);
	(*p_Type)[j] = objecttype;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_Resolution)[j] = s;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "(*p_Resolution)[%d] = %d\n",j,(*p_Resolution)[j]);
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_DefaultChannel)[j] = s;
	// BPPrintMessage(0,odInfo,"&&& DefaultChannel[%d] = %d\n",j,(*p_DefaultChannel)[j]);
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_Tref)[j] = (long) k;
	if(ReadFloat(sofile,&r,&pos) == MISSED) goto ERR;
	(*p_Quan)[j] = r;
	if(ReadOne(FALSE,FALSE,TRUE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo,"line3 = %s\n",*p_line);
	i = 0;
	pivbeg = (*p_line)[i++]-'0';
	pivend = (*p_line)[i++]-'0';
	pivbegon = (*p_line)[i++]-'0';
	pivendoff = (*p_line)[i++]-'0';
	pivmiddle = (*p_line)[i++]-'0';
	pivmiddleonoff = (*p_line)[i++]-'0';

	okrescale = (*p_line)[i++]-'0';

	(*p_FixScale)[j] = (*p_line)[i++]-'0';
	(*p_OkExpand)[j] = (*p_line)[i++]-'0';
	(*p_OkCompress)[j] = (*p_line)[i++]-'0';
	(*p_OkRelocate)[j] = (*p_line)[i++]-'0';
	(*p_BreakTempo)[j] = (*p_line)[i++]-'0';
	(*p_ContBeg)[j] = (*p_line)[i++]-'0';
	(*p_ContEnd)[j] = (*p_line)[i++]-'0';
	(*p_CoverBeg)[j] = (*p_line)[i++]-'0';
	(*p_CoverEnd)[j] = (*p_line)[i++]-'0';
	(*p_TruncBeg)[j] = (*p_line)[i++]-'0';
	(*p_TruncEnd)[j] = (*p_line)[i++]-'0';
	pivspec = (*p_line)[i++]-'0';

	(*p_PivType)[j] = pivbeg + 2 * pivend + 3 * pivbegon + 4 * pivendoff
		+ 5 * pivmiddle + 6 * pivmiddleonoff + 7 * pivspec;
	(*p_AlphaCtrl)[j] = (*p_line)[i++]-'0';
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // rescalemode
	if(s == -2) s = 1; // Fixing old bug
	(*p_RescaleMode)[j] = s;
	if((*p_RescaleMode)[j] == NEVER_RESCALE) (*p_FixScale)[j] = TRUE;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo,"RescaleMode = %d\n",(*p_RescaleMode)[j]);
	if(ReadFloat(sofile,&r,&pos) == MISSED) goto ERR;
	(*p_AlphaMin)[j] = r;
	if(ReadFloat(sofile,&r,&pos) == MISSED) goto ERR;
	(*p_AlphaMax)[j] = r;
	if(iv < 5) {	// Fixing a bug in default values
		(*p_AlphaMax)[j] = 10.;
		}
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // delaymode
	if(s == -2) s = 1; // Fixing old bug
	(*p_DelayMode)[j] = s;
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_MaxDelay)[j] = k;
	if(iv > 4) {
		if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // forwardmode
		if(s == -2) s = 1; // Fixing old bug
		(*p_ForwardMode)[j] = s;
		}
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_MaxForward)[j] = k;
	if(iv < 5) {	// Fixing a bug in default values
		(*p_MaxDelay)[j] = (*p_MaxForward)[j] = ZERO;
		}
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // Not used
/*	(*p_BreakTempoMode)[j] = s;
	thismode(s,mode); */
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR; // ???
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // contbegmode
	if(s == -2) s = 1; // Fixing old bug
	(*p_ContBegMode)[j] = s;
//	BPPrintMessage(0,odInfo,"@@@ p_ContBegMode = %s\n",s);
//	SaveStringAsJson(sojson,"ContBegMode","enum","Continuity at beginning mode",mode);
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_MaxBegGap)[j] = k;
	if(iv < 5) {	// Fixing a bug in default values
		(*p_MaxBegGap)[j] = ZERO;
		}
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // contendmode
	if(s == -2) s = 1; // Fixing old bug
	(*p_ContEndMode)[j] = s;
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_MaxEndGap)[j] = k;
	if(iv < 5) {	// Fixing a bug in default values
		(*p_MaxEndGap)[j] = ZERO;
		}
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // coverbegmode
	if(s == -2) s = 1; // Fixing old bug
	(*p_CoverBegMode)[j] = s;
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_MaxCoverBeg)[j] = k;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // coverendmode
	if(s == -2) s = 1; // Fixing old bug
	(*p_CoverEndMode)[j] = s;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo,"CoverEndMode = %d\n",(*p_CoverEndMode)[j]);
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_MaxCoverEnd)[j] = k;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo,"MaxCoverEnd = %ld\n",(*p_MaxCoverEnd)[j]);
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // truncbegmode
	if(s == -2) s = 1; // Fixing old bug
	(*p_TruncBegMode)[j] = s;
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_MaxTruncBeg)[j] = k;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo,"MaxTruncBeg = %ld\n",(*p_MaxTruncBeg)[j]);
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR; // truncendmode
	(*p_TruncEndMode)[j] = s;
	if(s == -2) s = 1; // Fixing old bug
	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_MaxTruncEnd)[j] = k;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	if(s == -2) s = 1; // Fixing old bug
	(*p_PivMode)[j] = s;
	if(ReadFloat(sofile,&r,&pos) == MISSED) goto ERR;
	(*p_PivPos)[j] = r;
	if(trace_load_prototypes) 
		BPPrintMessage(0,odInfo,"PivPos[%d] = %.2f\n",j,(*p_PivPos)[j]);
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_AlphaCtrlNr)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_AlphaCtrlChan)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_OkTransp)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_OkArticul)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_OkVolume)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_OkPan)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_OkMap)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_OkVelocity)[j] = s;
	if(ReadFloat(sofile,&r,&pos) == MISSED) goto ERR;
	(*p_PreRoll)[j] = r;
	if(ReadFloat(sofile,&r,&pos) == MISSED) goto ERR;
	(*p_PostRoll)[j] = r;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	if(s == -2) s = 1; // Fixing old bug
	(*p_PreRollMode)[j] = s; // Currently, PreRollMode is always FIXVALUE
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	if(s == -2) s = 1; // Fixing old bug
	(*p_PostRollMode)[j] = s; // Currently, PostRollMode is always FIXVALUE
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	if(s == -2) s = 1; // Fixing old bug
	(*p_CyclicMode)[j] = s;
	if(ReadFloat(sofile,&r,&pos) == MISSED) goto ERR;
	(*p_CyclicAfter)[j] = r;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_ForceIntegerCycles)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
//	(*p_DiscardNoteOffs)[j] = s; Obsolete
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_StrikeAgain)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_CsoundInstrumentMode)[j] = s;
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	(*p_CsoundInstr)[j] = s;

	if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
	(*p_Tpict)[j] = k;

	if(iv > 21) { // These are no longer used (object colors)
		if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
		if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
		if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
		}

	(*pp_CsoundTime)[j] = NULL;
	(*p_CompiledCsoundScore)[j] = 0;
//	(*p_CsoundSize)[j]= 0;
	(*pp_CsoundScore)[j] = NULL;
	(*pp_CsoundScoreText)[j] = NULL;

	// Read pp_CsoundScoreText
	if(ReadOne(FALSE,FALSE,TRUE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
	// StripHandle(p_line);
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "line2 = %s\n",*p_line);
	if(Mystrcmp(p_line,"_beginCsoundScore_") != 0) goto ERR;
	if(ReadOne(FALSE,FALSE,TRUE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
	strcpy(this_score,*p_line);
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "line4 = %s\n",*p_line);
	if((ptr = (Handle) GiveSpace(MyGetHandleSize((Handle)p_completeline))) == NULL) goto ERR;
	(*pp_CsoundScoreText)[j] = (char**) ptr;
	if(MystrcpyHandleToHandle(0,&((*pp_CsoundScoreText)[j]),p_completeline) != OK) goto ERR;
	if(ReadOne(FALSE,TRUE,TRUE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "line5 = %s\n",*p_line);
	if(Mystrcmp(p_completeline,"_endCsoundScore_") == 0) {
		CompileObjectScore(j,&longerCsound);
		if(trace_load_prototypes) BPPrintMessage(0,odInfo,"Compiled Csound score\n");
		goto READSIZE;
		}
	else goto ERR;

	READSIZE:
	if(ReadInteger(sofile,&s,&pos) == MISSED) goto ERR;
	if(trace_load_prototypes) BPPrintMessage(0,odInfo, "Size of MIDI code = %d\n",s);
	imax = s;
	p_b = NULL;
	(*p_PasteDone)[j] = FALSE;
	(*p_MIDIsize)[j] = (*p_Ifrom)[j] = ZERO;
	(*pp_MIDIcode)[j] = NULL;
	(*p_SilentObject)[j] = FALSE;
	if(imax > 0) {
		if((p_b = (MIDIcode**) GiveSpace((Size)sizeof(MIDIcode)*(imax+1))) == NULL) goto ERR;
		rep = OK;
		}
	if((*p_CsoundSize)[j] == 0) (*p_Dur)[j] = t1 = t2 = ZERO;
	if(imax > 0) {
		for(i=0,tm=ZERO,okt1=FALSE; i < imax; i++) {
			if(ReadLong(sofile,&k,&pos) == MISSED) goto ERR;
			if(Eucl(k,256L,(unsigned long*)&t,(unsigned long*)&kk) != 0) goto ERR;
			(*p_b)[i].byte = (int) kk;
			if(143L < kk  &&  kk < 160L) {   // NoteOn or NoteOff
				t2 = t;
				if(!okt1) {
					okt1 = TRUE;
					t1 = t;
					}
				}
			(*p_b)[i].time = (Milliseconds) t;
			}
		imax = i;
		if(trace_load_prototypes) BPPrintMessage(0,odInfo, "imax = %d\n",imax);
		if(MIDItoPrototype(FALSE,FALSE,j,p_b,imax) != OK) goto ERR;
		}
	if(CheckConsistency(j,TRUE) != OK) {
		BPPrintMessage(0,odError,"=> Inconsistency found in '%s'\n",*((*p_Bol)[j]));
		goto ERR;
		}
	if(trace_load_prototypes) 
		BPPrintMessage(0,odInfo, "CheckConsistency is OK for j = %d\n",j);

	if(ExportPrototypeAsJson(sojson,j,iv,imax,p_b,this_score) != OK) goto ERR;
	if(p_b != NULL && MyDisposeHandle((Handle*)&p_b) != OK) goto ERR;
	if(iv > 9) {
		if(ReadOne(FALSE,TRUE,TRUE,sofile,TRUE,&p_line,&p_completeline,&pos) == MISSED) goto ERR;
		if(p_completeline == NULL) {
			BPPrintMessage(0,odError,"=> Err. LoadObjectPrototypes(). p_completeline == NULL");
			goto ERR;
			}
		s = MyHandleLen(p_completeline);
		if(s > MAXFIELDCONTENT) {
			s = MAXFIELDCONTENT;
			(*p_completeline)[s] = '\0';
			}
		if((h = (Handle) GiveSpace((Size)(1+s) * sizeof(char))) == NULL) goto ERR;
		(*pp_Comment)[j] = (char**) h;
		if(sojson != NULL) {
			fputs("    \"Comment\": ", sojson);
			WriteJsonString(sojson,*p_completeline);
			}
		MystrcpyHandleToHandle(0,&((*pp_Comment)[j]),p_completeline);
		if(trace_load_prototypes) BPPrintMessage(0,odInfo,"Comment for %d = %s\n\n",j,*p_completeline);
		}
	if(sojson != NULL) fprintf(sojson,"\n  }");
	goto NEXTBOL;

	ERR:
	if(j > 1 && j < Jbol && (*p_Tref)[j] == ZERO) ResetPrototype(j);
	if(CheckEmergency() == OK) {
		BPPrintMessage(0,odInfo,"The sound-object file may be incomplete or in some unknown format. ");
		if(j > 1 && j < Jbol) {
			BPPrintMessage(0,odError,"An error occured while reading « %s »\n",*((*p_Bol)[j]));
			}
		else BPPrintMessage(0,odError,"Probably you created a new sound-object which is still empty\n");
		}
	else rep = ABORT;

	SORTIR:
	LoadOn--;
	MyDisposeHandle((Handle*)&p_line); MyDisposeHandle((Handle*)&p_completeline);
	my_fclose(sofile);
	ClosePrototypesExport(sojson,json_path);

	if(check_memory_use) BPPrintMessage(0,odInfo,"MemoryUsed end LoadObjectPrototypes = %ld i_ptr = %d\n",(long)MemoryUsed,i_ptr);

	if(rep == OK) {
		if(newbols) {
			ResizeObjectSpace(NO,Jbol + Jpatt,0);
			// BPPrintMessage(0,odInfo,"Resizing object space for Jbol = %d and Jpatt = %ld\n",Jbol,Jpatt);
			}
		}
	// rep = CompileCsoundObjects();
	CompiledCsObjects = TRUE;
	PrototypesLoaded = TRUE;
	Trace("SaveLoads1");
	return(rep);
	}

void thismode(int value,char mode[30]) {
	if(value == -2) value = 1; // Fixing old bug
	switch (value) {
		case PERCENT:
			strcpy(mode, "PERCENT");
			break;
		case FIXVALUE:
			strcpy(mode, "FIXVALUE");
			break;
		case IRRELEVANT:
			strcpy(mode, "IRRELEVANT");
			break;
		default:
			strcpy(mode, "UNKNOWN");
			break;
		}
	}

void thismode_csound(int value,char mode[30]) {
	switch(value) {
		case GLOBAL_CS:
			strcpy(mode,"GLOBAL_CS");
			break;
		case LOCAL_CS:
			strcpy(mode,"LOCAL_CS");
			break;
		default:
			strcpy(mode,"UNKNOWN");
			break;
		}
	}

void thismode_pivot(int value,char mode[30]) {
	switch (value) {
		case PIVBEG:
			strcpy(mode, "PIVBEG");
			break;
		case PIVEND:
			strcpy(mode, "PIVEND");
			break;
		case PIVBEGON:
			strcpy(mode, "PIVBEGON");
			break;
		case PIVENDOFF:
			strcpy(mode, "PIVENDOFF");
			break;
		case PIVMIDDLE:
			strcpy(mode, "PIVMIDDLE");
			break;
		case PIVMIDDLEONOFF:
			strcpy(mode, "PIVMIDDLEONOFF");
			break;
		case SETPIVOT:
			strcpy(mode, "SETPIVOT");
			break;
		default:
			strcpy(mode, "UNKNOWN");
			break;
		}
	}

void thismode_type(int value,char mode[30]) {
	switch (value) {
		case MIDI_TYPE:
			strcpy(mode, "MIDI_TYPE");
			break;
		case CSOUND_TYPE:
			strcpy(mode, "CSOUND_TYPE");
			break;
		case MIDI_CSOUND_TYPE:
			strcpy(mode, "MIDI_CSOUND_TYPE");
			break;
		default:
			strcpy(mode, "SILENT");
			break;
		}
	}

void thismode_rescale(int value,char mode[30]) {
	switch (value) {
		case OK_RESCALE:
			strcpy(mode, "OK_RESCALE");
			break;
		case NEVER_RESCALE:
			strcpy(mode, "NEVER_RESCALE");
			break;
		case DILATION_RATIO:
			strcpy(mode, "DILATION_RATIO");
			break;
		default:
			strcpy(mode, "UNKNOWN");
			break;
		}
	}

void thismode_channel(int value,char mode[30]) {
	switch (value) {
		case GLOBAL_CH:
			strcpy(mode, "GLOBAL_CH");
			break;
		case LOCAL_CH:
			strcpy(mode, "LOCAL_CH");
			break;
		default:
			strcpy(mode, "UNKNOWN"); // This never happens
			break;
		}
	}

char* read_file(const char *filename) {
	// Load the content of a text file as a single string
	FILE *file = fopen(filename, "r");
	if(!file) {
		perror("Unable to open file");
		return NULL;
		}
	// Get the file size
	fseek(file, 0, SEEK_END);
	long filesize = ftell(file);
	rewind(file);
	// Allocate memory and read the file
	char *data = (char *)malloc(filesize + 1);
	if(!data) {
		perror("Memory allocation failed");
		fclose(file);
		return NULL;
   		}
	size_t bytes_read = fread(data, 1, filesize, file);
	// In text mode, Windows converts CRLF to LF, so fewer bytes than 'filesize' may be read
	if(ferror(file) || (bytes_read < (size_t) filesize && !feof(file))) {
		BPPrintMessage(0,odError,"=> Error while reading file %s: read %zu bytes instead of %ld\n",filename,bytes_read,filesize);
		free(data);
		fclose(file);
		return NULL;
		}
	data[bytes_read] = '\0';
	fclose(file);
	return data;
	}

int SaveStringAsJson(FILE *sojson,const char *key,const char *unit,const char *name,const char* value) {
	if(sojson == NULL) return(MISSED);
	if(strlen(key) == 0 && strlen(unit) == 0)
		fprintf(sojson,"    \"%s\": \"%s\",\n", name, value);
	else if(strlen(unit) == 0)
		fprintf(sojson,"    \"%s\": {\n      \"key\": \"%s\",\n      \"value\": \"%s\"\n      },\n",name,key,value);
	else 
		fprintf(sojson,"    \"%s\": {\n      \"key\": \"%s\",\n      \"value\": \"%s\",\n      \"unit\": \"%s\"\n      },\n",name,key,value,unit);
	return(OK);
	}
int SaveIntAsJson(FILE *sojson,const char *key,const char *unit,const char *name,int value) {
	if(sojson == NULL) return(MISSED);
	if(strlen(key) == 0 && strlen(unit) == 0)
		fprintf(sojson,"    \"%s\": %d,\n", name, value);
	else if(strlen(unit) == 0)
		fprintf(sojson,"    \"%s\": {\n      \"key\": \"%s\",\n      \"value\": %d\n      },\n",name,key,value);
	else 
		fprintf(sojson,"    \"%s\": {\n      \"key\": \"%s\",\n      \"value\": %d,\n      \"unit\": \"%s\"\n      },\n",name,key,value,unit);
	return(OK);
	}
int SaveLongAsJson(FILE *sojson,const char *key,const char *unit,const char *name,long value) {
	if(sojson == NULL) return(MISSED);
	if(strlen(key) == 0 && strlen(unit) == 0)
		fprintf(sojson,"    \"%s\": %ld,\n", name, value);
	else if(strlen(unit) == 0)
		fprintf(sojson,"    \"%s\": {\n      \"key\": \"%s\",\n      \"value\": %ld\n      },\n",name,key,value);
	else 
		fprintf(sojson,"    \"%s\": {\n      \"key\": \"%s\",\n      \"value\": %ld,\n      \"unit\": \"%s\"\n      },\n",name,key,value,unit);
	return(OK);
	}
int SaveFloatAsJson(FILE *sojson,const char *key,const char *unit,const char *name,double value) {
	if(sojson == NULL) return(MISSED);
	if(strlen(key) == 0 && strlen(unit) == 0)
		fprintf(sojson,"    \"%s\": %.4f,\n", name, value);
	else if(strlen(unit) == 0)
		fprintf(sojson,"    \"%s\": {\n      \"key\": \"%s\",\n      \"value\": %.4f\n      },\n",name,key,value);
	else 
		fprintf(sojson,"    \"%s\": {\n      \"key\": \"%s\",\n      \"value\": %.4f,\n      \"unit\": \"%s\"\n      },\n",name,key,value,unit);
	return(OK);
	}

void WriteJsonString(FILE *f, const char *text) {
	const unsigned char *p = (const unsigned char *)text;
	fputc('"', f);
	while (*p != '\0') {
		switch (*p) {
			case '"':  fputs("\\\"", f); break;
			case '\\': fputs("\\\\", f); break;
			case '\b': fputs("\\b",  f); break;
			case '\f': fputs("\\f",  f); break;
			case '\n': fputs("\\n",  f); break;
			case '\r': fputs("\\r",  f); break;
			case '\t': fputs("\\t",  f); break;
			default:
				if(*p < 0x20) {
					fprintf(f, "\\u%04x", (unsigned int)*p);
					}
				else {
					fputc(*p, f);
					}
				break;
			}
		p++;
		}
	fputc('"', f);
	}

void delay(int number_of_seconds) {
	// Converting time into milli_seconds
	int milli_seconds = 1000 * number_of_seconds;
  
	// Storing start time
	clock_t start_time = clock();
  
	// looping till required time is not achieved
	while(clock() < start_time + milli_seconds);
	}