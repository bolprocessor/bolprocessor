/* Glossary.c (BP3) */

/*  This file is a part of Bol Processor
    Copyright (c) 1990-2000 by Bernard Bel, Jim Kippen and Srikumar K. Subramanian
    All rights reserved.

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

#include "-BP3.h"
#include "-BP3decl.h"

// 2026-12-06 Glossaries ("-gl" files) restored - by Claude
// A glossary defines variables used in grammars or data, e.g. "Violin --> _script(MIDI program 41)" in -gl.GeneralMIDI.
// Each line is a definition "[label] X --> right argument" or "Define X right argument", where X is a single variable,
// or a "Note convention = ..." instruction, which applies to the definitions that follow it.
// CompileGlossary() makes them the rules of a single SUB1 subgrammar, GlossGram (as in BP2, source/not_used/Glossary.c),
// and ApplyGlossary(), called by PlayBuffer1(), replaces every defined variable of the item by its definition before
// it is played. The item produced (text output) keeps the variables. A definition may use variables of the glossary.
// Variables defined in the glossary have bit 4 in p_VarStatus[] (bit 8 for those used in definitions), which
// ResetVariables(wGrammar) keeps, so the glossary is compiled once (CompiledGl), even when the grammar is compiled again.

#define MAXGLOSSARYPASSES 32	// Passes of ApplyGlossary(), in case definitions refer to one another

static int GlossaryLineIsDefine(char *line);
static tokenbyte **GlossaryDefinition(int j);
static int GlossaryRuleOf(int j);
static int GlossaryCircular(int irul,char **p_state);

int UpdateGlossary(void) {
	// Called before producing or playing items: compile the glossary once it is loaded (TEH[wGlossary])
	if(!LoadedGl || CompiledGl) return(OK);
	return(CompileGlossary());
	}


static int GlossaryLineIsDefine(char *line) {
	// "Define X ...", case ignored
	if(strlen(line) < 7) return(FALSE);
	if(!StartsWithNoCase(line,"Define")) return(FALSE);
	return(MySpace(line[6]));
	}


int CompileGlossary(void) {
	long pos,posmax;
	int i,is,j,r,gap,irul,maxrul,errors,meta,noteconventionmem,quote,type,posdir,changed,keep,undefined;
	long posdirl;
	char c,**p_line,*p,*p1,*p2,*left_start,*left_end,*right_start,line[MAXLIN],name[MAXLIN];
	tokenbyte **p_left,**p_right;
	p_context ppl,ppr;
	p_flaglist **h_flag;
	t_rule **ptr;

	if(CheckEmergency() != OK) return(ABORT);
	if(GlossGram.p_subgram != NULL && ReleaseGlossarySpace() != OK) return(ABORT);
	CompiledGl = TRUE;	// Even if it fails: errors are not reported again for each item
	if(!LoadedGl) return(OK);

	if(p_Var == NULL && GetVariableSpace() != OK) return(ABORT);
	if(p_Flagname == NULL && GetFlagSpace() != OK) return(ABORT);
	if(p_Script == NULL && GetScriptSpace() != OK) return(ABORT);

	BPPrintMessage(0,odInfo,"Compiling glossary %s\n",FileName[wGlossary]);

	// Count lines: an upper bound of the number of rules
	p_line = NULL;
	pos = ZERO; posmax = GetTextLength(wGlossary);
	maxrul = 0;
	while(ReadLine(NO,YES,wGlossary,&pos,posmax,&p_line,&gap) == OK) {
		if(p_line != NULL && (*p_line)[0] != '\0') maxrul++;
		}
	MyDisposeHandle((Handle*)&p_line);

	if((GlossGram.p_subgram = (t_subgram**) GiveZeroedSpace((Size)(2) * sizeof(t_subgram))) == NULL) return(ABORT);
	GlossGram.number_gram = 1;
	GlossGram.trueBP = GlossGram.hasTEMP = GlossGram.hasproc = FALSE;
	(*(GlossGram.p_subgram))[1].type = SUB1type;
	(*(GlossGram.p_subgram))[1].seed = NOSEED;
	(*(GlossGram.p_subgram))[1].number_rule = 0;
	if((ptr = (t_rule**) GiveZeroedSpace((Size)(maxrul + 1) * sizeof(t_rule))) == NULL) return(ABORT);
	(*(GlossGram.p_subgram))[1].p_rule = ptr;

	noteconventionmem = NoteConvention;
	CompileOn++;
	errors = 0; irul = 0; r = OK;
	pos = ZERO;
	while(ReadLine(NO,YES,wGlossary,&pos,posmax,&p_line,&gap) == OK) {
		if(p_line == NULL || (*p_line)[0] == '\0') continue;
		MystrcpyHandleToString(MAXLIN,0,line,p_line);
		// Remove a "//" comment at the end of the line (not between quotes), and trailing spaces
		quote = FALSE;
		for(i=0; (c=line[i]) != '\0'; i++) {
			if(c == '"') quote = !quote;
			if(!quote && c == '/' && line[i+1] == '/') {
				line[i] = '\0'; break;
				}
			}
		i = strlen(line) - 1;
		while(i >= 0 && MySpace(line[i])) line[i--] = '\0';
		is = 0;
		while(MySpace(line[is])) is++;
		if(line[is] == '\0') continue;
		// Header of the file and names of other files
		if(line[is] == '-' || line[is] == '+') continue;
		if(StartsWithNoCase(&line[is],"BP2 ") || StartsWithNoCase(&line[is],"BP3 ")) continue;
		// Label "[n]"
		if(line[is] == '[') {
			while(line[is] != ']' && line[is] != '\0') is++;
			if(line[is] == '\0') continue;	// A comment between brackets
			is++;
			while(MySpace(line[is])) is++;
			if(line[is] == '\0') continue;
			}
		p = &line[is];
		type = 0;
		if(GlossaryLineIsDefine(p)) {
			type = 1;
			left_start = p + 6;
			while(MySpace(*left_start)) left_start++;
			left_end = left_start;
			while(*left_end != '\0' && !MySpace(*left_end)) left_end++;
			right_start = left_end;
			}
		else if((p2 = strstr(p,Arrow[1])) != NULL) {	// "-->"
			type = 2;
			left_start = p;
			left_end = p2;
			while(left_end > left_start && MySpace(*(left_end - 1))) left_end--;
			right_start = p2 + strlen(Arrow[1]);
			}
		else {
			// Script instruction: only a note convention is meaningful in a glossary
			if(StartsWithNoCase(p,"Note convention")) {
				MystrcpyStringToHandle(&p_line,p);
				posdirl = -1L; changed = keep = 0;
				if(ExecScriptLine(NULL,wGlossary,FALSE,FALSE,p_line,ZERO,&posdirl,&changed,&keep) != OK) {
					BPPrintMessage(0,odError,"=> Glossary: incorrect instruction « %s »\n",p);
					errors++;
					}
				}
			else BPPrintMessage(0,odWarning,"=> Glossary: line ignored (neither a definition nor a note convention): « %s »\n",p);
			continue;
			}
		// Left argument: a single variable
		i = 0;
		for(p1 = left_start; p1 < left_end && i < MAXLIN - 1; p1++) name[i++] = *p1;
		name[i] = '\0';
		if(name[0] == '\0' || ((name[0] < 'A' || name[0] > 'Z') && name[0] != '|')) {
			BPPrintMessage(0,odError,"=> Glossary: the left argument must be a variable, starting with an uppercase character or '|': « %s »\n",p);
			errors++; continue;
			}
		for(i=1; name[i] != '\0'; i++) {
			if(name[0] != '|' && !OkChar(name[i])) {
				BPPrintMessage(0,odError,"=> Glossary: the left argument may contain only a variable: « %s »\n",p);
				errors++; break;
				}
			}
		if(name[i] != '\0') continue;
		p1 = &name[0]; p2 = &name[strlen(name) - 1];
		ppl = ppr = NULL; h_flag = NULL;
		p_left = Encode(&GlossGram,FALSE,TRUE,1,irul+1,&p1,&p2,&ppl,&ppr,&meta,4,&h_flag,FALSE,&r);
		if(r == ABORT || r == EXIT) goto QUIT;
		r = OK;
		if(p_left == NULL || (*p_left)[0] != T4 || (*p_left)[2] != TEND || (*p_left)[3] != TEND) {
			BPPrintMessage(0,odError,"=> Glossary: the left argument must be a single variable: « %s »\n",p);
			MyDisposeHandle((Handle*)&p_left);
			errors++; continue;
			}
		j = (*p_left)[1];
		for(i=1; i <= irul; i++) {
			if((*((*(GlossGram.p_subgram))[1].p_rule))[i].p_leftarg != NULL
					&& (*((*((*(GlossGram.p_subgram))[1].p_rule))[i].p_leftarg))[1] == j) break;
			}
		if(i <= irul) {
			BPPrintMessage(0,odError,"=> Glossary: variable « %s » is defined more than once\n",*((*p_Var)[j]));
			MyDisposeHandle((Handle*)&p_left);
			errors++; continue;
			}
		if((*p_VarStatus)[j] & 1)
			BPPrintMessage(0,odWarning,"=> Glossary: variable « %s » is also derived by the grammar, which is applied first\n",*((*p_Var)[j]));
		// Right argument
		p1 = right_start;
		while(MySpace(*p1)) p1++;
		if(*p1 == '\0') {
			BPPrintMessage(0,odError,"=> Glossary: empty definition of « %s »\n",*((*p_Var)[j]));
			MyDisposeHandle((Handle*)&p_left);
			errors++; continue;
			}
		p2 = p1 + strlen(p1) - 1;
		ppl = ppr = NULL; h_flag = NULL;
		p_right = Encode(&GlossGram,FALSE,TRUE,1,irul+1,&p1,&p2,&ppl,&ppr,&meta,8,&h_flag,TRUE,&r);
		if(r == ABORT || r == EXIT) {
			MyDisposeHandle((Handle*)&p_left);
			goto QUIT;
			}
		r = OK;
		if(p_right == NULL) {
			BPPrintMessage(0,odError,"=> Glossary: can't make sense of the definition of « %s »: « %s »\n",*((*p_Var)[j]),p);
			MyDisposeHandle((Handle*)&p_left);
			errors++; continue;
			}
		if(irul >= maxrul) {	// Shouldn't happen
			MyDisposeHandle((Handle*)&p_left);
			MyDisposeHandle((Handle*)&p_right);
			break;
			}
		irul++;
		(*((*(GlossGram.p_subgram))[1].p_rule))[irul].p_leftarg = p_left;
		(*((*(GlossGram.p_subgram))[1].p_rule))[irul].p_rightarg = p_right;
		(*((*(GlossGram.p_subgram))[1].p_rule))[irul].mode = 1;	// LEFT
		(*((*(GlossGram.p_subgram))[1].p_rule))[irul].operator = 1;
		(*((*(GlossGram.p_subgram))[1].p_rule))[irul].weight = (*((*(GlossGram.p_subgram))[1].p_rule))[irul].w = 127;
		(*(GlossGram.p_subgram))[1].number_rule = irul;
		}

	QUIT:
	MyDisposeHandle((Handle*)&p_line);
	NoteConvention = noteconventionmem;
	if(CompileOn) CompileOn--;
	if(r == ABORT || r == EXIT) {
		ReleaseGlossarySpace();
		CompiledGl = TRUE;
		return(r);
		}

	// Definitions which refer to themselves, directly or through others, would never end
	if(irul > 0) {
		char **p_state;
		int i2;
		if((p_state = (char**) GiveZeroedSpace((Size)(irul + 1) * sizeof(char))) == NULL) return(ABORT);
		for(i=1; i <= irul; i++) {
			for(i2=1; i2 <= irul; i2++) (*p_state)[i2] = 0;
			if(GlossaryCircular(i,p_state)) {
				j = (*((*((*(GlossGram.p_subgram))[1].p_rule))[i].p_leftarg))[1];
				BPPrintMessage(0,odError,"=> Glossary: the definition of « %s » refers to itself, directly or through other definitions\n",*((*p_Var)[j]));
				errors++;
				}
			}
		MyDisposeHandle((Handle*)&p_state);
		}

	// Variables used in definitions and defined nowhere
	if(!errors && irul > 0) {
		undefined = 0;
		for(j=1; j <= Jvar; j++) {
			if(((*p_VarStatus)[j] & 8) && !((*p_VarStatus)[j] & (1 + 4))) {
				if(undefined == 0) BPPrintMessage(0,odWarning,"=> Glossary: undefined variable(s) in definitions:");
				BPPrintMessage(0,odWarning," %s",*((*p_Var)[j]));
				undefined++;
				}
			}
		if(undefined) BPPrintMessage(0,odWarning,"\n");
		}
	if(errors) {
		BPPrintMessage(0,odError,"=> Glossary %s: %d error(s)\n",FileName[wGlossary],errors);
		ReleaseGlossarySpace();
		CompiledGl = TRUE;
		return(MISSED);
		}
	if(irul == 0) {
		ReleaseGlossarySpace();
		CompiledGl = TRUE;
		return(OK);
		}
	BPPrintMessage(0,odInfo,"Glossary compiled: %d definition(s)\n",irul);
	return(OK);
	}


int ReleaseGlossarySpace(void) {
	int irul,j;
	Handle ptr;

	if(GlossGram.p_subgram != NULL) {
		if((*(GlossGram.p_subgram))[1].p_rule != NULL) {
			for(irul=1; irul < (MyGetHandleSize((Handle)(*(GlossGram.p_subgram))[1].p_rule) / sizeof(t_rule)); irul++) {
				ptr = (Handle) (*((*(GlossGram.p_subgram))[1].p_rule))[irul].p_leftarg;
				MyDisposeHandle(&ptr);
				ptr = (Handle) (*((*(GlossGram.p_subgram))[1].p_rule))[irul].p_rightarg;
				MyDisposeHandle(&ptr);
				}
			ptr = (Handle) (*(GlossGram.p_subgram))[1].p_rule;
			MyDisposeHandle(&ptr);
			(*(GlossGram.p_subgram))[1].p_rule = NULL;
			}
		ptr = (Handle) GlossGram.p_subgram;
		MyDisposeHandle(&ptr);
		}
	GlossGram.p_subgram = NULL;
	GlossGram.number_gram = 0;
	CompiledGl = FALSE;
	// Variables are no longer defined by the glossary
	if(p_VarStatus != NULL) {
		for(j=1; j < (MyGetHandleSize((Handle)p_VarStatus) / sizeof(int)); j++)
			(*p_VarStatus)[j] = (*p_VarStatus)[j] & ~(4 + 8);
		}
	return(OK);
	}


static tokenbyte **GlossaryDefinition(int j) {
	// Right argument of the rule defining variable j, or NULL
	int irul,nrul;
	tokenbyte **p_left;

	if(GlossGram.p_subgram == NULL || (*(GlossGram.p_subgram))[1].p_rule == NULL) return(NULL);
	nrul = (*(GlossGram.p_subgram))[1].number_rule;
	for(irul=1; irul <= nrul; irul++) {
		p_left = (*((*(GlossGram.p_subgram))[1].p_rule))[irul].p_leftarg;
		if(p_left != NULL && (*p_left)[1] == j) return((*((*(GlossGram.p_subgram))[1].p_rule))[irul].p_rightarg);
		}
	return(NULL);
	}


static int GlossaryRuleOf(int j) {
	// Index of the rule defining variable j, or 0
	int irul,nrul;
	tokenbyte **p_left;

	if(GlossGram.p_subgram == NULL || (*(GlossGram.p_subgram))[1].p_rule == NULL) return(0);
	nrul = (*(GlossGram.p_subgram))[1].number_rule;
	for(irul=1; irul <= nrul; irul++) {
		p_left = (*((*(GlossGram.p_subgram))[1].p_rule))[irul].p_leftarg;
		if(p_left != NULL && (*p_left)[1] == j) return(irul);
		}
	return(0);
	}


static int GlossaryCircular(int irul,char **p_state) {
	// TRUE if the definition of rule irul leads back to a definition being explored (state 1). State 2: explored, no cycle
	long k;
	int jrul;
	tokenbyte **p_def;

	if((*p_state)[irul] == 1) return(TRUE);
	if((*p_state)[irul] == 2) return(FALSE);
	(*p_state)[irul] = 1;
	p_def = (*((*(GlossGram.p_subgram))[1].p_rule))[irul].p_rightarg;
	for(k=0; ((*p_def)[k] != TEND) || ((*p_def)[k+1] != TEND); k+=2) {
		if((*p_def)[k] != T4) continue;
		if((jrul = GlossaryRuleOf((*p_def)[k+1])) == 0) continue;
		if(GlossaryCircular(jrul,p_state)) return(TRUE);
		}
	(*p_state)[irul] = 2;
	return(FALSE);
	}


int ApplyGlossary(tokenbyte ***pp_buff) {
	// Replace every variable of the item defined in the glossary by its definition. Called by PlayBuffer1()
	int pass,found,j;
	long i,k,n,length,newlength,lengthdef;
	tokenbyte m,**p_def,**p_new;

	if(GlossGram.p_subgram == NULL || pp_buff == NULL || *pp_buff == NULL || p_VarStatus == NULL) return(OK);
	for(pass=0; pass < MAXGLOSSARYPASSES; pass++) {
		// Length of the result
		found = FALSE;
		newlength = 0;
		for(i=0; ((m=(**pp_buff)[i]) != TEND) || ((**pp_buff)[i+1] != TEND); i+=2) {
			if(m == T4 && (j=(**pp_buff)[i+1]) > 0 && j <= Jvar && ((*p_VarStatus)[j] & 4)
					&& (p_def=GlossaryDefinition(j)) != NULL) {
				found = TRUE;
				for(k=0; ((*p_def)[k] != TEND) || ((*p_def)[k+1] != TEND); k+=2) newlength += 2;
				}
			else newlength += 2;
			}
		if(!found) return(OK);
		length = i;
		if((p_new = (tokenbyte**) GiveSpace((Size)(newlength + 2) * sizeof(tokenbyte))) == NULL) return(ABORT);
		n = 0;
		for(i=0; i < length; i+=2) {
			m = (**pp_buff)[i];
			if(m == T4 && (j=(**pp_buff)[i+1]) > 0 && j <= Jvar && ((*p_VarStatus)[j] & 4)
					&& (p_def=GlossaryDefinition(j)) != NULL) {
				lengthdef = 0;
				for(k=0; ((*p_def)[k] != TEND) || ((*p_def)[k+1] != TEND); k+=2) lengthdef += 2;
				for(k=0; k < lengthdef; k++) (*p_new)[n++] = (*p_def)[k];
				}
			else {
				(*p_new)[n++] = m;
				(*p_new)[n++] = (**pp_buff)[i+1];
				}
			}
		(*p_new)[n++] = TEND; (*p_new)[n++] = TEND;
		// Copy back to the item's handle, which the caller keeps
		if(MyGetHandleSize((Handle)*pp_buff) < (Size) n * sizeof(tokenbyte)) {
			if(MySetHandleSize((Handle*)pp_buff,(Size) n * sizeof(tokenbyte)) != OK) {
				MyDisposeHandle((Handle*)&p_new);
				return(ABORT);
				}
			}
		for(i=0; i < n; i++) (**pp_buff)[i] = (*p_new)[i];
		MyDisposeHandle((Handle*)&p_new);
		}
	BPPrintMessage(0,odError,"=> Glossary: definitions refer to one another endlessly. Some variables were not replaced\n");
	return(OK);
	}


// 2026-12-18 Numbers of a glossary in an interaction file - by Claude
// A glossary may give names to the numbers specific to a device, e.g. "Define Green 21" (colour of a pad of the
// Akai APC mini mk2) in -gl.AKAI_APCmini. ApplyInteraction() calls GlossaryNumbersInLine() for each line of the
// interaction file, which replaces each word defined in the glossary (TEH[wGlossary], read as text) by a single
// integer with that integer: "colour Green" becomes "colour 21", "controller #Fader1" "controller #48".
// Other words are left unchanged.

static int GlossaryNumber(const char *name,long *p_value) {
	// TRUE if the glossary defines 'name' as a single integer, written to *p_value
	long pos,posmax,value;
	int i,is,gap,quote,found,len;
	char c,**p_line,*p,*q,*right,line[MAXLIN];

	if(!LoadedGl || name[0] == '\0') return(FALSE);
	len = strlen(name);
	found = FALSE;
	p_line = NULL;
	pos = ZERO; posmax = GetTextLength(wGlossary);
	while(!found && ReadLine(NO,YES,wGlossary,&pos,posmax,&p_line,&gap) == OK) {
		if(p_line == NULL || (*p_line)[0] == '\0') continue;
		MystrcpyHandleToString(MAXLIN,0,line,p_line);
		quote = FALSE;
		for(i=0; (c=line[i]) != '\0'; i++) {
			if(c == '"') quote = !quote;
			if(!quote && c == '/' && line[i+1] == '/') {
				line[i] = '\0'; break;
				}
			}
		i = strlen(line) - 1;
		while(i >= 0 && MySpace(line[i])) line[i--] = '\0';
		is = 0;
		while(MySpace(line[is])) is++;
		if(line[is] == '[') {	// Label
			while(line[is] != ']' && line[is] != '\0') is++;
			if(line[is] == '\0') continue;
			is++;
			while(MySpace(line[is])) is++;
			}
		p = &line[is];
		if(GlossaryLineIsDefine(p)) {
			p += 6;
			while(MySpace(*p)) p++;
			if(strncmp(p,name,len) != 0 || !MySpace(p[len])) continue;
			right = p + len;
			}
		else if((q = strstr(p,Arrow[1])) != NULL) {	// "-->"
			if(strncmp(p,name,len) != 0) continue;
			for(p += len; p < q && MySpace(*p); p++);
			if(p != q) continue;
			right = q + strlen(Arrow[1]);
			}
		else continue;
		while(MySpace(*right)) right++;
		p = right;
		if(*p == '-' || *p == '+') p++;
		if(!isdigit((unsigned char)*p)) break;	// Defined, but not as a number
		while(isdigit((unsigned char)*p)) p++;
		if(*p != '\0') break;
		value = atol(right);
		*p_value = value;
		found = TRUE;
		}
	MyDisposeHandle((Handle*)&p_line);
	return(found);
	}


int GlossaryNumbersInLine(char ***pp_line) {
	// Replaces the words of the line that the glossary defines as integers. Returns TRUE if the line changed.
	char *s,word[MAXLIN],result[MAXLIN];
	int i,j,k,changed;
	long value;

	if(!LoadedGl || *pp_line == NULL) return(FALSE);
	s = **pp_line;
	changed = FALSE;
	i = k = 0;
	while(s[i] != '\0' && k < MAXLIN - 24) {
		if(((s[i] >= 'A' && s[i] <= 'Z') || s[i] == '|') && (i == 0 || !OkChar(s[i-1]) || s[i-1] == '#')) {
			// A word that may be a variable (starting with an uppercase character or '|', as in CompileGlossary())
			j = 0;
			word[j++] = s[i];
			while(OkChar(s[i+j]) && j < MAXLIN - 1) {
				word[j] = s[i+j]; j++;
				}
			word[j] = '\0';
			if(GlossaryNumber(word,&value)) {
				k += sprintf(&result[k],"%ld",value);
				changed = TRUE;
				}
			else {
				if(k + j >= MAXLIN - 24) break;
				strcpy(&result[k],word); k += j;
				}
			i += j;
			s = **pp_line;
			continue;
			}
		result[k++] = s[i++];
		}
	if(!changed) return(FALSE);
	result[k] = '\0';
	if(s[i] != '\0') return(FALSE);	// Too long: left unchanged
	MystrcpyStringToHandle(pp_line,result);
	return(TRUE);
	}
