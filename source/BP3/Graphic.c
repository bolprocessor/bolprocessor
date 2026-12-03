// Graphic.c (BP3)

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

// extern FILE * imagePtr;

char graphic_scheme[] = "canvas";
int resize = 4; // Rescaling the image to get high resolution
long max_coordinate = 16383; // Nobody knows why this fits! Added by BB 2021-03-23 
int Lastx2[MAXKEY];
// 2026-11-17 When the pianoroll follows a tonal scale (see PreparePianoroll()), y position of each key below the top line of the note scale, proportional to its pitch in cents - by Claude
static int RollKeyY[MAXKEY];
static int RollUsesScale = FALSE;

// Flags for debugging:
int trace_graphic = 0;
int try_pivots = 0;
int try_separate_labels = 0;
int try_synchro_tag = 0;
int trace_draw_piano_note = 0;

int DrawItem(int w,SoundObjectInstanceParameters **p_object,Milliseconds **p_t1,
	Milliseconds **p_t2,long kmax,long tmin,long tmax,
	unsigned long imax,int nmin,int nmax,unsigned long **p_imaxseq,int kmode,
	int interruptok,
	Milliseconds **p_delta) {
	int linenum,old_linenum,linemax,maxlines,hrect,htext,morespace,**p_morespace,
		nseq,leftoffset,topoffset,rep,maxslideh,maxslidev,linemin,tab,key,
		edge,foundone,overflow,xc,scale,i_scale,result,moved_up,moved,linepitch,jj;
	long pivloc,t1,tt1,t2,endxmax,endymax,endx,y,i,j,k,yruler,preroll,postroll,
		**p_endx,endy,**p_endy,**p_top,trbeg,trend;
	Rect r, r2;
	char label[BOLSIZE+5];
	char line[BOLSIZE+5],line2[BOLSIZE+1],someline[200];
	char* thisline;
	unsigned char c;
	p_list **waitlist;

	// BPPrintMessage(1,odInfo,"@ DrawItem() ItemNumber = %ld, MaxItemsProduce = %d\n",ItemNumber,MaxItemsProduce);
	// note 15 (real-time Csound)
	if(!ShowGraphic || (!rtMIDI && (!CsoundRT || CsRTDumpName != NULL) && ((MaxItemsProduce > 0) && (ItemNumber > MaxItemsProduce)))) {
		return OK;
		}
	if(!ShowObjectGraph) return(OK);
	// BPPrintMessage(1,odInfo,"Creating image %d based on objects\n",N_image);
	if(tmin == Infpos) {
		BPPrintMessage(0,odError,"=> Err. DrawObject(). tmin == Infpos\n");
		return(OK);
		}
	if(CheckLoadedPrototypes() != OK) {
		BPPrintMessage(0,odInfo,"No sound-object prototypes have been loaded. Graphic is cancelled.\n");
		return(OK);
		}
	// BPPrintMessage(0,odInfo,"Drawing graphics in ‘objects’ mode...\n");
	if(trace_graphic) BPPrintMessage(0,odInfo,"Jbol = %d Jpatt = %d\n",Jbol,Jpatt);

	rep = OK;
	GraphicOn = TRUE; overflow = FALSE;
	maxlines = (int) MaxObjects + 1;
	Hzero[w] = Vzero[w] = 0;
	Vmin[w] = INT_MAX; Vmax[w] = - 1;

	if((p_morespace = (int**) GiveSpace((Size)maxlines*sizeof(int))) == NULL)
		return(ABORT);
	if((p_endx = (long**) GiveSpace((Size)maxlines*sizeof(long))) == NULL)
		return(ABORT);
	if((p_endy = (long**) GiveSpace((Size)maxlines*sizeof(long))) == NULL)
		return(ABORT);
	if((p_top = (long**) GiveSpace((Size)maxlines*sizeof(long))) == NULL)
		return(ABORT);
		
	hrect = 13;
	htext = 13;
	// 2026-11-11 Constant vertical distance between lines: room for the object and its label underneath,
	// plus room for pivots above sound-objects. Previously it depended on 'morespace' of the line above,
	// which can change after objects of the next line have been drawn - fixed by Claude
	linepitch = hrect + htext + 6;
	for(k = 2; k <= kmax; k++) {
		jj = (*p_Instance)[k].object;
		if(jj < 0) jj = -jj;
		if(try_pivots || (jj > 1 && jj < Jbol)) {
			linepitch += 8;
			break;
			}
		}
	leftoffset = hrect - (tmin * GraphicScaleP) / GraphicScaleQ / 10;
	// BPPrintMessage(0,odInfo,"hrect = %d, tmin = %ld, leftoffset = %d\n",hrect,(long)tmin,leftoffset);
	if(leftoffset < 20) {
		if(leftoffset < -10) BPPrintMessage(0,odError,"=> Fixed leftoffset = %d\n",leftoffset);
		leftoffset = 20; // Added BB 2021-03-13
		}
	topoffset = (4 * htext) + 8;
	r.top = 0;
	r.bottom = r.top + topoffset + MaxObjects * (hrect + htext);
	r.left = 0;
	endxmax = leftoffset + ((tmax - tmin) * GraphicScaleP) / GraphicScaleQ / 10
		+ BOLSIZE * 10;
	if(trace_graphic) 
		BPPrintMessage(1,odInfo,"GraphicScaleP = %d GraphicScaleQ = %d tmin = %d tmax =%d endxmax = %d\n",GraphicScaleP,GraphicScaleQ,tmin,tmax,endxmax);
	if(endxmax < 100) endxmax = 100;

	// 2026-11-15 The width of an image is written when it is finalized. Finalize the previous image (e.g. the pianoroll) before changing WidthMax, otherwise it gets the width of this one and may be cropped - fixed by Claude
	if(imagePtr != NULL) EndImageFile();
	if(WidthMax < 32000) WidthMax = 2 * endxmax + 40;
	//	BPPrintMessage(0,odInfo,"WidthMax (2) = %ld\n",WidthMax);
	if(WidthMax > 32000) {
		BPPrintMessage(0,odInfo,"\nImage width %ld was too large: it has been cropped to 32000\n",(long)WidthMax);
		WidthMax = endxmax = 32000;
		}
	r.right = r.left + endxmax;

	rep = DrawItemBackground(&r,imax,htext,hrect,leftoffset,interruptok,p_delta,&yruler,
		topoffset,&overflow,"objects");
	if(rep != OK || overflow || imagePtr == NULL) goto ENDGRAPH;

	// Now draw sound objects

	linenum = linemin = 0; linemax = 1;
	(*p_endx)[linenum] = (*p_endx)[linemax] = endx = endxmax = endymax = 0;
	(*p_top)[linenum] = topoffset;
	(*p_morespace)[linenum] = (*p_morespace)[linemax] = 0;
	// if(0 < Hmin[w]) Hmin[w] = 0;
	// if(0 < Vmin[w]) Vmin[w] = 0;
	Hmin[w] = 0;
	Vmin[w] = 0;
	if(trace_graphic) 
		BPPrintMessage(1,odInfo,"\ntopoffset = %ld nmax = %d maxlines = %d\n",(long)topoffset,nmax,maxlines);
	for(nseq = nmin; nseq <= nmax; nseq++) {
		if(trace_graphic) BPPrintMessage(1,odInfo,"\nnseq = %d\n",nseq);
		foundone = FALSE;
		for(i=ZERO; i < (*p_imaxseq)[nseq] && i <= imax; i++) {
			k = (*((*p_Seq)[nseq]))[i];
			if(trace_graphic) {
			//	if(k > 0) 
				BPPrintMessage(1,odInfo,"k = %d \n",k);
			//	else BPPrintMessage(0,odInfo,"_");
				}
			if(k < 0) BPPrintMessage(0,odError,"=> Err. 'k' in DrawItem(): nseq = %ld, i = %ld, k = %ld\n",(long)nseq,(long)i,(long)k);
			if(k < 2) continue;	// Reject '_' and '-'
			if(kmode) {
				if(trace_graphic) BPPrintMessage(1,odInfo,"kmode = TRUE\n");
				if(p_object == NULL) {
					BPPrintMessage(0,odError,"=> Err. DrawObject(). p_object == NULL\n");
					return(ABORT);
					}
				t1 = (*p_object)[k].starttime;
				t2 = (*p_object)[k].endtime;
				if(ShowAllObjects && (*p_Instance)[k].object == 1 && t2 == t1 && p_T != NULL) {
					// 2026-11-10: a silence has a null duration in the time-setting, which must not change. Only for the display,
					// it lasts until the next object of its line (item #1 "C4 - D4" of -da.bad_graphic) - fixed by Claude
					long inext = i;
					while(inext < (*p_imaxseq)[nseq] && (*((*p_Seq)[nseq]))[++inext] == 0);
					if(inext <= (*p_imaxseq)[nseq] && (*((*p_Seq)[nseq]))[inext] > 0)
						t2 = t1 + ((*p_T)[inext] - (*p_T)[i]) / CorrectionFactor;
					}
				}
			else {
				if(trace_graphic) BPPrintMessage(0,odInfo,"kmode = FALSE\n");
				t1 = (*p_t1)[i];
				t2 = (*p_t2)[i];
				}
			if(trace_graphic) BPPrintMessage(0,odInfo,"GraphicScaleP = %ld GraphicScaleQ = %ld, t1 = %ld t2 = %ld\n",GraphicScaleP,GraphicScaleQ,(long)t1,(long)t2);
			t1 =  (t1 * GraphicScaleP) / GraphicScaleQ / 10;
			t2 =  (t2 * GraphicScaleP) / GraphicScaleQ / 10;
			j = (*p_Instance)[k].object; // Beware: j < 0 for out-time objects
			if(trace_graphic) BPPrintMessage(0,odInfo,"j = %ld t1 = %d t2 = %d endx = %ld\n",(long)j,t1,t2,(long)endx);
			trbeg = ((*p_Instance)[k].truncbeg * GraphicScaleP) / GraphicScaleQ / 10;
			tt1 = leftoffset + t1 - trbeg;
			trend = ((*p_Instance)[k].truncend * GraphicScaleP) / GraphicScaleQ / 10;
			if(try_synchro_tag || ((*p_ObjectSpecs)[k] != NULL && (waitlist=WaitList(k)) != NULL)) {
				// Draw synchronization tag
				y = yruler + 8;
				stroke_style("green");
				pen_size(8,0);
				for(edge=3; edge > 0; edge--) {
					draw_line(tt1,y,tt1 + edge,y + (2* edge),"");
					draw_line(tt1,y,tt1 - (2* edge),y,"");
					draw_line(tt1,y,tt1 + edge,y - (2* edge),"");
					}
				stroke_style("black");
				pen_size(1,0);
				}
			if(ShowAllObjects) {
				if(j == 0) continue;
				}
			else {
				if(j == 0 || j == 1 || j == -1) continue;
				}
			if(OutCsound || MIDImicrotonality) {
				scale = (*p_Instance)[k].scale;
				if(trace_graphic)
					BPPrintMessage(0,odInfo,"j = %d k = %d scale = %d NumberScales = %d, DefaultScaleParam = %d\n",j,k,scale,NumberScales,DefaultScaleParam);
				if(scale < 0) i_scale = -1;
				else if(scale == 0) {
					i_scale = 0;
					if(trace_scale) BPPrintMessage(0,odInfo,"Default scale will be used\n");
					}
				else {
					i_scale = FindScale(scale);
					}
				}
			else i_scale = -1;
			if(j > 0) {
				if(j >= Jbol && j < 16384) my_sprintf(line,"%s",*((*p_Patt)[j-Jbol]));
				else {
					if(j < 16364) {
						my_sprintf(line,"%s",*((*p_Bol)[j]));
						if(trace_graphic) BPPrintMessage(0,odInfo,"(*p_Bol)[%ld] = %s\n",(long)j,line);
						}
					else {
						key = j - 16384;
						if((*p_Instance)[k].transposefirst)
							TransposeKey(&key,(*p_Instance)[k].transposition);
						key = ExpandKey(key,(*p_Instance)[k].xpandkey,(*p_Instance)[k].xpandval);
						if(!(*p_Instance)[k].transposefirst)
							TransposeKey(&key,(*p_Instance)[k].transposition);
						key = MapThisKey(key,0.,(*p_Instance)[k].mapmode,
							&((*p_Instance)[k].map0),
							&((*p_Instance)[k].map1));
						PrintThisNote(i_scale,key,0,-1,line);
						// 2026-11-19 Names "key#NN" carry no octave number, so the octave above 'key#60' was also written 'key#60' - fixed by Claude
						if(strncmp(line,"key#",4) == 0 && isdigit(line[4])) my_sprintf(line,"key#%d",key);
						if(trace_scale) BPPrintMessage(0,odInfo,"DrawItem i_scale = %d\n",i_scale);
						}
					}
				}
			else {
				j = -j;
				if(j < 16364) my_sprintf(line,"<<%s>>",*((*p_Bol)[j]));
					else {
						strcpy(line,"<<");
						key = j - 16384;
						if((*p_Instance)[k].transposefirst)
							TransposeKey(&key,(*p_Instance)[k].transposition);
						key = ExpandKey(key,(*p_Instance)[k].xpandkey,(*p_Instance)[k].xpandval);
						if(!(*p_Instance)[k].transposefirst)
							TransposeKey(&key,(*p_Instance)[k].transposition);
						key = MapThisKey(key,0.,(*p_Instance)[k].mapmode,
							&((*p_Instance)[k].map0),
							&((*p_Instance)[k].map1));
						PrintThisNote(i_scale,key,0,-1,line2);
						if(strncmp(line2,"key#",4) == 0 && isdigit(line2[4])) my_sprintf(line2,"key#%d",key); // 2026-11-19 As above
						strcat(line,line2);
						strcat(line,">>");
						}
				}
			if(ShowAllObjects) {
				my_sprintf(line2," (#%ld)",(long)k);
				strcat(line,line2);
				}
			for(xc = 0; xc < strlen(line); xc++) {
				c = (unsigned char) line[xc];
				if(c == '"') label[xc] = '-';
				else label[xc] = line[xc];
				}
			label[xc] = '\0';
			tab = ((int) t2 - (int) t1 - strlen(line)) / 2;
			if(tab < 2) tt1 = (int) t1 + leftoffset + 1 + tab;
			if(trace_graphic) BPPrintMessage(0,odInfo,"t1 = %ld t2 = %ld tt1= %ld (*p_endx)[%ld] = %ld\n",(long)t1,(long)t2,(long)tt1,(long)linenum,(long)(*p_endx)[linenum]);
		//	if(endx < t2) endx = t2;
			old_linenum = linenum;
		//	if(tt1 < (*p_endx)[linenum]) { // Fixed by BB 2021-01-30 = Now we try to push up every object
				for(linenum=linemin; linenum <= linemax; linenum++) { 
					if(trace_graphic) BPPrintMessage(0,odInfo,"+ linenum = %ld linemax = %ld (*p_morespace)[linenum] = %ld, (*p_endx)[linenum] = %ld\n",(long)linenum,(long)linemax,(long)(*p_morespace)[linenum],(long)(*p_endx)[linenum]);
			//		if(tt1 > (*p_endx)[linenum]) goto CONT;
					if(tt1 >= (*p_endx)[linenum]) goto CONT; // Fixed by BB 2021-02-03
					}
				linemax = linenum; // Fixed by BB 2021-01-30
				(*p_endx)[linemax] = 0; // Fixed by BB 2021-01-30
				(*p_morespace)[linenum] = 0;
			//	linemax = linenum + 1;
				foundone = TRUE;
				if(trace_graphic) BPPrintMessage(0,odInfo,"New linenum = %ld\n",(long)linenum);
				if(linenum >= maxlines) {
					BPPrintMessage(0,odError,"=> Err. (1) linenum = %ld  maxlines = %ld  DrawItem()\n",
						(long)linenum,(long)maxlines);
					rep = ABORT;
					goto ENDGRAPH;
					}
				endx = (*p_endx)[linenum] = 0;
		//		}
	CONT:
			if(old_linenum != linenum) {
		//	if(linenum < linemax) {
				if(trace_graphic) BPPrintMessage(0,odInfo,"Moved from line %d to line %d\n",old_linenum,linenum);
				moved_up =  TRUE;
				}
			else moved_up = FALSE;
			if(linenum > 0) {
				(*p_top)[linenum] = (*p_top)[linenum-1] + linepitch; // 2026-11-11 was hrect + htext * (2 + (*p_morespace)[linenum-1])
			//	if(!moved_up) (*p_morespace)[linenum] = (*p_morespace)[linenum-1];  // Fixed by BB 2021-01-31
			//	if(!moved_up) (*p_morespace)[linenum] = 0;  // Fixed by BB 2021-01-31
				}
			morespace = (*p_morespace)[linenum];
			preroll = postroll = ZERO;
			if(j > 1 && j < Jbol) {
				if((*p_PreRollMode)[j] == FIXVALUE) preroll = (*p_PreRoll)[j];
				else preroll = (*p_Instance)[k].beta * (*p_PreRoll)[j];
				if((*p_Instance)[k].beta == 0.) preroll = 0.;
				preroll = (preroll * GraphicScaleP) / GraphicScaleQ / 10L;
				if((*p_PostRollMode)[j] == FIXVALUE) postroll = (*p_PostRoll)[j];
				else postroll = (*p_Instance)[k].beta * (*p_PostRoll)[j];
				if((*p_Instance)[k].beta == 0.) postroll = 0.;
				postroll = (postroll * GraphicScaleP) / GraphicScaleQ / 10L;
				// BPPrintMessage(0,odInfo,"&&&& Dur[%d] = %ld\n",j,(*p_Dur)[j]);
				if((*p_PivMode)[j] == FIXVALUE)
					pivloc = (long) ((*p_PivPos)[j] * GraphicScaleP) / GraphicScaleQ / 10L;
				else
					pivloc = (long) ((*p_Instance)[k].beta * (*p_PivPos)[j] * (*p_Dur)[j] * GraphicScaleP) / GraphicScaleQ / 1000L;
				if(preroll < ZERO) pivloc -= preroll;
				}
			else pivloc = 0.;
			pivloc -= trbeg;
			if((*p_top)[linenum] <= 0) {
				BPPrintMessage(0,odError,"=> Error Graphic linenum = %ld top <= 0\n",(long)linenum);
				(*p_top)[linenum] = 0;
				}
			if(morespace < 0) {
				BPPrintMessage(0,odError,"=> Error Graphic morespace < 0\n");
				morespace = 0;
				}
			
			if(trace_graphic) 
				BPPrintMessage(0,odInfo,"\nRunning DrawObject(%s) for t1 = %ld t2= %ld linenum = %ld, endx = %ld morespace = %ld, top = %ld\n",label,(long)t1,(long)t2,(long)linenum,(long)endx,(long)morespace,(long)(*p_top)[linenum]);
					
			// 2026-11-10: has the time-setting moved the object, e.g. because of its continuity property? The pivot
			// of an object that has not moved is at the time of its column (*p_T)[i]. Random time (_rndtime) is not counted.
			// Below 2 ms, the difference comes from roundings (item #4 of -da.bad_graphic) - fixed by Claude
			moved = 0;
			if(kmode && p_T != NULL && j > 1 && j < Jbol && (*p_Instance)[k].randomtime == 0) {
				double pivms,pre,shift;
				if((*p_PivMode)[j] == FIXVALUE) pivms = (*p_PivPos)[j];
				else pivms = (*p_Instance)[k].beta * (*p_PivPos)[j] * (*p_Dur)[j] / 100.;
				if((*p_PreRollMode)[j] == FIXVALUE) pre = (*p_PreRoll)[j];
				else pre = (*p_Instance)[k].beta * (*p_PreRoll)[j];
				if((*p_Instance)[k].beta == 0.) pre = 0.;
				if(pre < 0.) pivms -= pre;
				pivms -= (*p_Instance)[k].truncbeg;
				shift = (*p_Instance)[k].starttime + pivms - (*p_T)[i];
				if(shift <= -2.) moved = -1;
				else if(shift >= 2.) moved = 1;
				if(trace_graphic) BPPrintMessage(0,odInfo,"k = %ld j = %ld T = %ld starttime = %ld shift = %.1f ms\n",(long)k,(long)j,(long)(*p_T)[i],(long)(*p_Instance)[k].starttime,shift);
				}
			if(DrawObject(j,label,moved_up,moved,(*p_Instance)[k].beta,(*p_top)[linenum],hrect,htext,leftoffset,pivloc,t1,t2,trbeg,trend,&morespace,&endx,&endy,preroll,postroll) == ABORT) {
				rep = OK;
				goto ENDGRAPH;
				}
			if(trace_graphic) BPPrintMessage(0,odInfo,"endx = %ld linenum = %ld\n",(long)endx,(long)linenum);
			(*p_morespace)[linenum] = morespace;
			(*p_endx)[linenum] = endx;
			(*p_endy)[linenum] = endy;
			if(endx > Hmax[w]) Hmax[w] = endx;
			if(endy > Vmax[w]) Vmax[w] = endy;
			if((*p_endx)[linenum] > endxmax) endxmax = (*p_endx)[linenum];
			if((*p_endy)[linenum] > endymax) endymax = (*p_endy)[linenum];
			
			if(trace_graphic) BPPrintMessage(0,odInfo,"linenum = %ld, linemax = %ld, morespace[%ld] = %ld\n",(long)linenum,(long)linemax,(long)linenum,(long)(*p_morespace)[linenum]);
			}
		if(foundone) {
			linemax += 1;
			(*p_morespace)[linemax] = 0; // Fixed by BB 2021-01-31
			(*p_endx)[linemax] = 0; // Fixed by BB 2021-01-31
			}
		if(trace_graphic) BPPrintMessage(0,odInfo,"linenum = %ld, linemax = %ld, (*p_top)[linenum] = %ld\n",(long)linenum,(long)linemax,(long)(*p_top)[linenum]);
		if(linenum >= maxlines) {
			BPPrintMessage(0,odError,"=> Err. (2) linenum = %ld  maxlines = %ld in DrawItem()\n",(long)linenum,(long)maxlines);
			rep = ABORT;
			goto ENDGRAPH;
			}
	//	endx = (*p_endx)[linenum] = 0; // Fixed by BB 2021-01-30
	//	(*p_morespace)[linenum] = 0; // Fixed by BB 2021-01-31
		if(imagePtr != NULL) fflush(imagePtr);
		}

	ENDGRAPH:

	QUIT:
	// 2026-11-15 The ruler goes to 'tmax', which may be the end of the rightmost object (TimeSet() note 21).
	// Leave room for its last label, which starts 10 pixels left of its tick, with about 7 pixels per character - fixed by Claude
	if(endxmax < (leftoffset + (tmax * GraphicScaleP) / GraphicScaleQ / 10 + 50))
		endxmax = leftoffset + (tmax * GraphicScaleP) / GraphicScaleQ / 10 + 50;
	if(WidthMax < 32000) WidthMax = 2 * endxmax + 40;
	// BPPrintMessage(0,odInfo,"WidthMax (1) = %ld\n",WidthMax);
	if(WidthMax > 32000) {
		BPPrintMessage(0,odInfo,"\nImage width %d was too large: it has been cropped to 32000\n",WidthMax);
		WidthMax = endxmax = 32000;
		}

	// BPPrintMessage(0,odInfo,"endymax = %ld\n",endymax);
	HeightMax = 2 * endymax + 20;
	// BPPrintMessage(0,odInfo,"HeightMax (1) = %ld\n",HeightMax);
	if(HeightMax > 32000) {
		BPPrintMessage(0,odInfo,"\nImage height %d was too large: it has been cropped to 32767\n",HeightMax);
		HeightMax = endymax = 32000;
		}

	MyDisposeHandle((Handle*)&p_morespace);
	MyDisposeHandle((Handle*)&p_top);
	MyDisposeHandle((Handle*)&p_endx);
	MyDisposeHandle((Handle*)&p_endy);
	GraphicOn = FALSE;
	return OK;
//	rep = EndImageFile();
//	return(rep);
	}


int DrawObject(int j, char *label, int moved_up, int moved, double beta, int top, int hrect, int htext, int leftoffset, long pivloc, long t1, long t2, long trbeg, long trend, int *p_morespace, long *p_endx, long *p_endy, long preroll, long postroll) {
	// Pattern pat;
	Rect r,r1,r2,r3;
	int tab,rep,x_startpivot,y_startpivot;
	long x;
	double xx,preperiod,objectperiod;

	if(imagePtr == NULL) {
		ShowGraphic = FALSE;
		return OK;
		}
	
	r.top = top;
	r.left = (int)t1 + leftoffset;
	r.right = (int)t2 + leftoffset;
	r.bottom = r.top + hrect;
	if(trace_graphic) 
		BPPrintMessage(0,odInfo,"j = %ld, leftoffset = %d,  t1 = %ld, t2 = %ld, endx = %ld\n",(long)j,leftoffset,t1,t2,(*p_endx));

	// Erase background 
	r2 = r;
	resize_rect(&r2,+2,+2);
	erase_rect(&r2);

	// Draw box
	pen_size(4,0);
	stroke_style("black");
	stroke_rect(&r);

	if(trace_graphic) {
		my_sprintf(Message,"j = %ld, r.left = %ld, r.right = %ld, r.top = %ld, r.bottom = %ld\n",(long)j,(long)r.left,(long)r.right,(long)r.top,(long)r.bottom);
		BPPrintMessage(0,odInfo,Message);
		}
	r2 = r;
	resize_rect(&r2,-1,-1);
	if(trace_graphic) {
		my_sprintf(Message,"j = %ld, r2.left = %ld, r2.right = %ld, r2.top = %ld, r2.bottom = %ld\n",(long)j,(long)r2.left,(long)r2.right,(long)r2.top,(long)r2.bottom);
		BPPrintMessage(0,odInfo,Message);
		}
	if(j >= Jbol && j < 16384) { // Time pattern
		fill_rect(&r2,"LightCyan");
		}
	else {
		// 2026-11-10: the silence '-' (j = 1) is filled like a note, not hatched as an empty object - fixed by Claude
		if(j > 1 && j < 16384 && (*p_MIDIsize)[j] == ZERO && (*p_CsoundSize)[j] == ZERO) // Empty object
			fill_rect_hatched(&r2,"Cornsilk");
		else fill_rect(&r2,"Cornsilk");
		}
	// 2026-11-15 Hatch the part of a MIDI sound-object that comes after its last NoteOff, such as a fade-out of
	// volume controllers. Lines go the other way and have another colour than those of the pre-roll and post-roll.
	// The stream starts at r.left - trbeg, plus the duration of a negative pre-roll (FixObjectTimings()) - added by Claude
	if(j > 1 && j < Jbol) {
		long toff = LastNoteOffTime(j);
		if(toff >= ZERO) {
			r3 = r2;
			r3.left = r.left - trbeg + (int)(toff * beta * GraphicScaleP / GraphicScaleQ / 10.);
			if(preroll < ZERO) r3.left -= preroll;
			if(r3.left < r2.left) r3.left = r2.left;
			if(r3.left < r3.right - 1) fill_rect_hatched_style(&r3,"Cornsilk","Coral",TRUE);
			}
		}
	// Draw preroll and postroll
	if(preroll < ZERO) {
		r1.top = top;
		r1.left = r.left - trbeg;
		r1.bottom = r1.top + hrect;
		r1.right = r1.left - (int)(preroll);
	//	resize_rect(&r1,-1,-1);
		fill_rect_hatched(&r1,"lightgrey");
		}
	if(postroll > ZERO) {
		r1.top = top;
		r1.right = r.right + trend;
		r1.left = r1.right - (int)(postroll);
		r1.bottom = r1.top + hrect;
	//	resize_rect(&r1,-1,-1);
		fill_rect_hatched(&r1,"lightgrey");
		}

	// Draw gray rectangles indicating truncated parts
	if(trbeg > 0L) {
		r1.top = top;
		r1.left = r.left - (int)(trbeg);
		r1.bottom = r1.top + hrect;
		r1.right = r.left;
		resize_rect(&r1,-2,-2);
		erase_rect(&r1);
		resize_rect(&r1,2,2);
		stroke_style("grey");
		stroke_rect(&r1);
		stroke_style("black");
		}
	if(trend > 0L) {
		r2.top = top; r2.left = r.right;
		r2.bottom = r2.top + hrect;
		r2.right = r2.left + (int)trend;
		resize_rect(&r2,-2,-2);
		erase_rect(&r2);
		resize_rect(&r2,2,2);
		stroke_style("grey");
		stroke_rect(&r2);
		stroke_style("black");
		}

	// Draw period(s)
	GetPeriod(j,beta,&objectperiod,&preperiod);

	
	if(objectperiod > EPSILON) {
		objectperiod = (objectperiod * (double) GraphicScaleP) / GraphicScaleQ / 10.;
		preperiod = (preperiod * (double) GraphicScaleP) / GraphicScaleQ / 10.;
		if(j > 1 && j < Jbol) {
			if(preroll < ZERO) preperiod -= preroll;
			}
		xx = r.left - trbeg + preperiod;
		stroke_style("grey");
		while(objectperiod > 3 && xx < (r.right - 1)) {
			draw_line(xx,top+1,xx,(top+1+hrect-2),"");
			xx += objectperiod;
			}
		stroke_style("black");
		}

	// Draw pivot
	if(try_pivots || (j > 0 && j < Jbol)) {
		x_startpivot = r.left + (int) pivloc;
		
		// Erase background above pivot
		pen_size(25,0); 
		stroke_style("white");
		y_startpivot = r.top - 8;
		draw_line((x_startpivot - 2),y_startpivot,(x_startpivot + 2),y_startpivot,"");
		
		// Now draw vertical line of pivot (if non relocatable)
		y_startpivot = r.top - 7;
		pen_size(6,0); 
		stroke_style("red");
		if(j > 16383 || (*p_OkRelocate)[j]) {
			draw_line((x_startpivot-2),(y_startpivot+3),(x_startpivot+2),(y_startpivot+3),"round");
			}
		else {
			draw_line(x_startpivot,y_startpivot,x_startpivot,(y_startpivot + 5),"");
			my_sprintf(Message,"Pivot x = %ld, y = %ld\n",(long)x_startpivot,(long)y_startpivot);
			if(trace_graphic) BPPrintMessage(0,odInfo,Message);
			}
		
		// Now draw arrow of pivot
		y_startpivot += 5;
		draw_line(x_startpivot,y_startpivot,(x_startpivot-2),(y_startpivot - 2),"");
		draw_line(x_startpivot,y_startpivot,(x_startpivot+2),(y_startpivot - 2),"");

		// 2026-11-10: short line above the pivot if the time-setting has moved the object. It points
		// to where the object would have been: to the right if it was moved to the left, and vice-versa - fixed by Claude
		if(moved != 0) {
			y_startpivot = r.top - 6; // Just above the triangle of the pivot
			draw_line(x_startpivot,y_startpivot,(x_startpivot - 6 * moved),y_startpivot,"round");
			}
		pen_size(1,0);
		
		// The following is a line connecting the pivot to the object if needed
		y_startpivot = r.top;
		draw_line(x_startpivot,y_startpivot,(r.left - trbeg),y_startpivot,"");
		stroke_style("black");
		}

	// Draw label

	tab = (r.right - r.left - 8 * strlen(label)) / 2;
	*p_endx = t2 + leftoffset + trend;
	if(!try_separate_labels &&  tab > 1) {
		fill_text(label,(r.left + tab),r.bottom - 2);
		// *p_endx = t2 + leftoffset + trend;
		*p_endy = r.bottom;
		}
	else {	// Can't write label inside rectangle
		if(t1 == t2) { // Draw out-time object
			pen_size(10,0);
			draw_line(r.left,r.top,r.left,(r.bottom + 1),"round");
			pen_size(1,0);
			}
		if(moved_up) { // Fixed by BB 2021-01-31
			r.left = r.right + 2; // Write label on the right side
			r.right = r.left + (8 * strlen(label));
			r.bottom -= 1;
		//	r.bottom = r.top + htext;
			*p_endy = r.bottom + 2;
			}
		else {
		//	r.right += 6 * strlen(label); // Write label under the object
			r.right = r.left + (8 * strlen(label));
			r.top = r.bottom + 1;
			r.bottom = r.top + htext + 1;
			*p_endy = r.bottom + 12;
			*p_morespace = 1; // Fixed by BB 2021-01-31
			r.left -= 1;
			}
		erase_rect(&r);
		fill_text(label,r.left + 1,r.bottom - 1);
		if(*p_endx < (r.right + 1)) *p_endx = r.right + 1;
	//	*p_morespace += 1;
		}
	return(OK);
	}


/* int DrawSequence(int nseq,SoundObjectInstanceParameters **p_object,Milliseconds **p_t1,
	Milliseconds **p_t2,long kmax,unsigned long imax,unsigned long **p_imaxseq,
	int kmode,long **p_ddelta0,long **p_ddelta1,long **p_ddelta2) {
	int j,result;
	Milliseconds t,tmin,tmax,**p_delta;
	unsigned long i,im,k;

	BPPrintMessage(0,odInfo,"Drawing sequence\n");
	tmin = Infpos; tmax = Infneg;
	im = imax;
	if(im >  (*p_imaxseq)[nseq]) im =  (*p_imaxseq)[nseq];
	if((p_delta=(Milliseconds**) GiveSpace((Size) (im+1) * sizeof(Milliseconds))) == NULL)
		return(ABORT);
	// for(i=1L; i <= im; i++) {
	for(i=ZERO; i <= im; i++) { // Fixed by BB 2021-03-22
		k = (*((*p_Seq)[nseq]))[i];
		(*p_delta)[i] = (*p_ddelta0)[i] + (*p_ddelta1)[i] + (*p_ddelta2)[i];
		if(k < 2) continue;
		if(kmode) {
			if(p_object == NULL) {
				BPPrintMessage(0,odError,"=> Err. DrawSequence(). p_object == NULL\n");
				return(ABORT);
				}
			if((t = (*p_object)[k].starttime - (*p_Instance)[k].truncbeg) < tmin) tmin = t;
			if((t = (*p_object)[k].endtime + (*p_Instance)[k].truncend) > tmax) tmax = t;
			}
		else {
			if((t = (*p_t1)[i] - (*p_Instance)[k].truncbeg) < tmin) tmin = t;
			if((t = (*p_t2)[i] + (*p_Instance)[k].truncend) > tmax) tmax = t;
			}
		}
	result = OK;
	result = DrawItem(wGraphic,p_object,p_t1,p_t2,kmax,tmin,tmax,im,nseq,nseq,p_imaxseq,
		kmode,FALSE,p_delta);
	MyDisposeHandle((Handle*)&p_delta);
	return(result);
	} */


int DrawPrototype(int j,int w,Rect *p_frame) { // THIS IS NOT (YET?) USED because prototypes are drawn on the PHP interface
	Rect r,r1;
	int jj,x,xmin,xmax,oldx,y,rep,htext,topoffset;
	// GrafPtr saveport;
	long i,t,tmin,tmax,pivpos,maxbeggap,maxendgap;
	double p,k,preroll,postroll,preperiod,objectperiod,grscale;
	Str255 label;
	char line[BOLSIZE+10];
	Milliseconds maxcover1,maxcover2,maxgap1,maxgap2,maxtrunc1,maxtrunc2,dur;
	short oldfont,oldsize;
	// Pattern pat;

	if(w < 0 || w >= WMAX) return(MISSED);
	if(!GrafWindow[w]) {
	//	BPPrintMessage(0,odError,"=> Err. DrawPrototype(). !GrafWindow[w]");
		return(MISSED);
		}
	if(j < 2 || j >= Jbol) return(OK);
	rep = OK;

	// GetPort(&saveport);
	// SetPortWindowPort(Window[w]);
	// KillDiagrams(w);
	/* if(p_Picture[1] != NULL) {
	//	KillPicture(p_Picture[1]);
		p_Picture[1] = NULL;
		} */
	/* r = (*p_frame);
	ClipRect(&r); */
	// p_Picture[1] = OpenPicture(&r);
	PictureWindow[1] = w;
	PictRect[1] = r;
	/* oldsize = GetPortTextSize(GetWindowPort(Window[w]));
	oldfont = GetPortTextFont(GetWindowPort(Window[w]));
	TextFont(kFontIDCourier); TextSize(WindowTextSize[w]);
	PenNormal();
	erase_rect(&r); */
	// FillRect(&r,GetQDGlobalsWhite(&pat));
	/* stroke_style(&Black);
	pen_size(2,2);
	FrameRect(&r);
	PenNormal(); */
	// htext = WindowTextSize[w] + 2;
	htext = 12 + 2;
	if((*p_MIDIsize)[j] <= ZERO && (*p_CsoundSize)[j] <= ZERO) {
		my_sprintf(Message,"Sound-object is empty");
	//	c2pstrcpy(label, Message);
	/*	move_to((p_frame->left + p_frame->right - strlen(label))/2,
			(p_frame->top + p_frame->bottom - htext)/2);
		fill_text(label); */
	/*	{
			pen_size(3,3);
			for(i=0; i < MAXCHAN; i++) {
				stroke_style(&(PianoColor[i]));
				FrameRect(&r);
				resize_rect(&r,3,3);
				}
			} */
	//	stroke_style(&Black);
		goto QUIT;
		}
	else {
	/*	resize_rect(&r,2,2);
		stroke_style(&White);
		PenMode(patCopy);
		PaintRect(&r);
		stroke_style(&Black); */
		}
	topoffset = 6 * htext;
	GetPrePostRoll(j,&preroll,&postroll);  // WRONG!

	// Calculate leftmost date 'tmin'
	if((*p_PivMode)[j] == PERCENT) pivpos = ((*p_PivPos)[j] * (*p_Dur)[j]) / 100L;
	else pivpos = (*p_PivPos)[j];
	if(preroll < 0.) tmin = 0;
	else tmin = - preroll;
	if(pivpos < tmin) tmin = pivpos;
	maxbeggap = -1L;
	if((*p_ContBeg)[j]) {
		if((*p_ContBegMode)[j] == PERCENT)
			maxbeggap = ((*p_MaxBegGap)[j] * (*p_Dur)[j]) / 100L;
		else maxbeggap = (*p_MaxBegGap)[j];
		}
	if(maxbeggap > ZERO && maxbeggap < (*p_Dur)[j] && -maxbeggap < tmin)
		tmin = -maxbeggap;

	// Calculate rightmost date 'tmax'
	if(postroll >= ZERO) tmax = (*p_Dur)[j];
	else tmax = (*p_Dur)[j] - postroll;
	if(pivpos > tmax) tmax = pivpos;
	maxendgap = -1L;
	if((*p_ContEnd)[j]) {
		if((*p_ContEndMode)[j] == PERCENT)
			maxendgap = ((*p_MaxEndGap)[j] * (*p_Dur)[j]) / 100L;
		else maxendgap = (*p_MaxEndGap)[j];
		}
	if((maxendgap > ZERO) && maxendgap < (*p_Dur)[j] && ((*p_Dur)[j] + maxendgap) > tmax)
		tmax = (*p_Dur)[j] + maxendgap;
	if((tmax - tmin) < ZERO) {
	//	BPPrintMessage(0,odError,"=> Err1. DrawPrototype()");
		rep = ABORT; goto QUIT;
		}
	xmin = p_frame->left + 3 * htext;
	xmax = p_frame->right - 3 * htext;
	if((tmax - tmin) > EPSILON) {
		grscale = ((double)(xmax - xmin)) / (tmax - tmin);
		}
	else grscale = 0.;

	/* PenNormal();
	stroke_style(&Black); */

	// Draw time ruler
	y = r.top + htext + 2;
	/* move_to(xmin,y); line_to(xmax,y);
	PenNormal(); */
	p = 0.1;
	if(grscale > 0.001) {
		while((grscale * p) < ((xmax - xmin) / 20.)) p = 10. * p;
		for(i=jj=0; ; i++,jj++) {
			x = xmin + (int)(i * grscale * p);
			if(x > xmax) break;
			switch(jj) {
				case 0:
				case 10:
					jj = 0; /* pen_size(2,1);
					move_to(x,y); line_to(x,y+6);
					PenNormal(); */
					break;
				case 5:
				//	move_to(x,y); line_to(x,y+5);
					break;
				default:
				//	move_to(x,y); line_to(x,y+3);
					break;
				}
			}
		y = r.top + htext + 1;
		my_sprintf(line,"0");
	//	c2pstrcpy(label, line);
	//	move_to(xmin - strlen(label)/2,y); fill_text(label);
		k = 20.; while((k * grscale * p) > (xmax - xmin)) k = k / 2.;
		for(i=1; ; i++) {
			my_sprintf(line,"%.2fs",((double)i) * (k * p) / 1000.);
			// c2pstrcpy(label, line);
			x = xmin + k * i * grscale * p - strlen(line)/2;
			if(x > xmax) break;
		//	move_to(x,y);
		//	fill_text(label);
			}
		}
	dur = (*p_Dur)[j];
	// stroke_style(&Black);
	// Draw covered parts
	maxcover1 = maxcover2 = dur;
	if((*p_CoverBeg)[j]) {
		if((*p_CoverBegMode)[j] == FIXVALUE) maxcover1 = (*p_MaxCoverBeg)[j];
		else maxcover1 = (dur * (*p_MaxCoverBeg)[j]) / 100.;
		}
	if((*p_CoverEnd)[j]) {
		if((*p_CoverEndMode)[j] == FIXVALUE) maxcover2 = (*p_MaxCoverEnd)[j];
		else maxcover2 = (dur * (*p_MaxCoverEnd)[j]) / 100.;
		}
	r.top = p_frame->top + 2 * htext + 5;
	r.bottom = r.top + htext;
	r.left = p_frame->left + 2;
	if(((*p_CoverBeg)[j] && (*p_CoverEnd)[j]) || (maxcover1 == dur && maxcover2 == dur)) {
		my_sprintf(line,"This object may be entirely covered");
		}
	else {
		if(maxcover1+maxcover2 > dur) {
			if(maxcover1 < dur) maxcover2 = dur - maxcover1;
			else maxcover1 = dur - maxcover2;
			}
		r.right = xmin + grscale * (maxcover1 - tmin);
		r.left = xmin + grscale * (dur - tmin - maxcover2);
		r.right = p_frame->right - 2;
		}
	// Draw continuity
	maxgap1 = maxgap2 = INT_MAX;
	if((*p_ContBeg)[j]) {
		if((*p_ContBegMode)[j] == FIXVALUE) maxgap1 = (*p_MaxBegGap)[j];
		else maxgap1 = (dur * (*p_MaxBegGap)[j]) / 100.;
		}
	if((*p_ContEnd)[j]) {
		if((*p_ContEndMode)[j] == FIXVALUE) maxgap2 = (*p_MaxEndGap)[j];
		else maxgap2 = (dur * (*p_MaxEndGap)[j]) / 100.;
		}
	r.top = p_frame->top + topoffset + 1;
	r.bottom = r.top + htext - 2;
	r.left = p_frame->left + 2;
	r.right = xmin + grscale * (- tmin - maxgap1);
	if(maxgap1 < INT_MAX && r.right > r.left) {
	/*	stroke_style(&Color[SoundObjectC]);
		PenPat(GetQDGlobalsGray(&pat));
		PenMode(patOr);
		PaintRect(&r);
		stroke_style(&Black);
		PenNormal();
		move_to(p_frame->left + 3,r.bottom + htext + 1);
		fill_text("\pContBeg"); */
		}
	else {
	/*	move_to(p_frame->left + 3,r.bottom + htext + 1);
		fill_text("\p#ContBeg"); */
		}
	r.left = xmin + grscale * (dur - tmin + maxgap2);
	r.right = p_frame->right - 2;
	if(maxgap2 < INT_MAX && r.right > r.left) {
	/*	stroke_style(&Color[SoundObjectC]);
		PenPat(GetQDGlobalsGray(&pat));
		PenMode(patOr);
		PaintRect(&r);
		stroke_style(&Black);
		PenNormal();
		move_to(p_frame->right - strlen("ContEnd") - 3,r.bottom + htext + 1);
		fill_text("\pContEnd"); */
		}
	else {
	/*	move_to(p_frame->right - strlen("#ContEnd") - 3,r.bottom + htext + 1);
		fill_text("\p#ContEnd"); */
		}
	// Draw truncated parts
	/* PenNormal();
	stroke_style(&Blue); */
	maxtrunc1 = maxtrunc2 = dur;
	if((*p_TruncBeg)[j]) {
		if((*p_TruncBegMode)[j] == FIXVALUE) maxtrunc1 = (*p_MaxTruncBeg)[j];
		else maxtrunc1 = (dur * (*p_MaxTruncBeg)[j]) / 100.;
		}

	if((*p_TruncEnd)[j]) {
		if((*p_TruncEndMode)[j] == FIXVALUE) maxtrunc2 = (*p_MaxTruncEnd)[j];
		else maxtrunc2 = (dur * (*p_MaxTruncEnd)[j]) / 100.;
		}

	y = p_frame->top + topoffset + 4 * htext;
	if(maxtrunc1 > 0 && maxtrunc1 <= dur) {
		x = xmin + grscale * (- tmin);
		x = xmin + grscale * (- tmin + maxtrunc1);
		y = p_frame->top + topoffset + 4 * htext - 1;
		x = xmin + grscale * (- tmin);
		y += htext;
		}
	y = p_frame->top + topoffset + 6 * htext;
	if(maxtrunc2 > 0 && maxtrunc2 <= dur) {
		x = xmin + grscale * (dur - tmin);
		x = xmin + grscale * (dur - tmin - maxtrunc2);
		y = p_frame->top + topoffset + 6 * htext - 1;
		x = xmin + grscale * (dur - tmin) - 1;
		y += htext;
	//	fill_text("TruncEnd");
		}
	else {
		if(maxtrunc1 > 0 && maxtrunc1 <= dur) {
			y = p_frame->top + topoffset + 7 * htext - 1;
			}
		else {
			y = p_frame->top + topoffset + 5 * htext - 1;
			}
		}

	y += htext + htext;
	x = p_frame->right - strlen("BreakTempo") - 3;

	y += htext + htext;
	x = p_frame->left + 4;
	if((*p_FixScale)[j]) {} // fill_text("\pNever rescale");
	else {
		if((*p_OkExpand)[j] && (*p_OkCompress)[j]) {} //  fill_text("\pRescale at will");
		else {
			if(!(*p_OkExpand)[j] && !(*p_OkCompress)[j]) {} //  fill_text("\pRescale within limits");
			else {
				y += htext + 2;
				x = p_frame->left + 4;
				}
			}
		}

	r.top = p_frame->top + topoffset;
	r.left = xmin + grscale * (-tmin);
	r.bottom = r.top + htext;
	r.right = r.left + grscale * dur;
	if(r.right == r.left) r.right += 1;

	// Draw period if any
	GetPeriod(j,1.,&objectperiod,&preperiod);
	if(objectperiod > EPSILON) {
		y = r.top - htext;
		x = r.left + (grscale * preperiod);
		}

	// Draw rectangle of object
	/* stroke_style(&Color[SoundObjectC]);
	PenPat(GetQDGlobalsGray(&pat));
	PenMode(patOr);
	PaintRect(&r);
	PenPat(GetQDGlobalsBlack(&pat));
	stroke_style(&Color[TerminalC]);
	FrameRect(&r);
	PenNormal(); */

	// Show Csound messages
	// stroke_style(&Red);
	t = - preroll;
	oldx = -1;
	for(i=0; i < (*p_CsoundSize)[j]; i++) {
		t += (*((*pp_CsoundTime)[j]))[i];
		x = r.left + grscale * t;
		if(x > (oldx + 1)) {
		//	move_to(x,r.top-1); line_to(x,r.bottom);
			oldx = x;
			}
		}
	// stroke_style(&Black);

	// Show MIDI messages
	// stroke_style(&Black);
	t = - preroll;
	oldx = -1;
	for(i=0; i < (*p_MIDIsize)[j]; i++) {
		t += (*((*pp_MIDIcode)[j]))[i].time;
		x = r.left + grscale * t;
		if(x > (oldx + 1)) {
		//	move_to(x,r.top+1); line_to(x,r.bottom-2);
			oldx = x;
			}
		}
	// Draw label
	my_sprintf(Message,"%s",*((*p_Bol)[j]));
	// c2pstrcpy(label, Message);
	r1.left = r.left + (r.right - r.left - strlen(line)) / 2 - 1;
	r1.right = r.right - (r.right - r.left - strlen(line)) / 2 - 1;
	r1.top = r.top + 2;
	r1.bottom = r.bottom - 2;
		
	if((*p_Tref)[j] > EPSILON) {
		// Draw vertical line of pivot (if non relocatable)
	/*	move_to(r.left + (int) (grscale*pivpos),r.top - 7);
		pen_size(2,2); 
		stroke_style(&Color[PivotC]);
		if(j > 16383 || (*p_OkRelocate)[j]) Move(0,5);
		else Line(0,5); */	
		// Draw arrow of pivot
	/*	Line(-2,-2); Line(4,0); Line(-2,2);
		PenNormal(); */
		
		// The following is a line connecting the pivot to the object if needed
	/*	move_to(r.left + (int) (grscale*pivpos),r.top);
		line_to(r.left,r.top); */
		}
	else {
	/*	move_to(r.left,r.top - 1);
		fill_text("\pSmooth object: no pivot"); */
		}
	// Draw vertical red line
	if(xmax > xmin) {
		if((*p_Tpict)[iProto] == Infneg) {
			if(Hpos == -1) Hpos = xmin + grscale * (- tmin);
			(*p_Tpict)[iProto] = tmin + ((Hpos - xmin) * (tmax - tmin))/ (xmax - xmin);
			}
		else Hpos = (((*p_Tpict)[iProto] - tmin) * grscale) + xmin;
		if((*p_Tpict)[iProto] != ZERO) {
		/*	move_to(Hpos,p_frame->top+1);
			stroke_style(&Red);
			line_to(Hpos,p_frame->bottom - htext - htext);
			stroke_style(&Black); */
			my_sprintf(Message,"%ld ms",(long)(*p_Tpict)[iProto]);
		//	c2pstrcpy(label, Message);
			if(Hpos + (strlen(line) / 2) > (p_frame->right - 2))
				x = p_frame->right - 2 - strlen(line);
			else x = Hpos - (strlen(line) / 2);
			if(x < (p_frame->left + 2)) x = p_frame->left + 2;
		/*	move_to(x,p_frame->bottom - htext);
			fill_text(label); */
			}
		}
	// Csound instrument status
	if((*p_Type)[iProto] & 4) {
		if((*p_CsoundInstr)[iProto] > 0)
			my_sprintf(Message,"Force to Csound instrument %ld",(long)(*p_CsoundInstr)[iProto]);
		else if((*p_CsoundInstr)[iProto] == 0) my_sprintf(Message,"Force to current Csound instrument");
			else my_sprintf(Message,"Never change Csound instruments");
	//	c2pstrcpy(label, Message);
		x = p_frame->right - 4 - strlen(line);
	/*	move_to(x,p_frame->bottom - (4 * htext));
		fill_text(label); */
		}
	else {
		if((*p_CsoundInstrumentMode)[iProto] >= 1) {
			my_sprintf(Message,"Send MIDI messages to Csound instrument %ld",
				(long)(*p_CsoundInstrumentMode)[iProto]);
		//	c2pstrcpy(label, Message);
			x = p_frame->right - 4 - strlen(line);
		/*	move_to(x,p_frame->bottom - (4 * htext));
			fill_text(label); */
			}
		}
	// MIDI channel status
	// BPPrintMessage(0,odInfo,"=> ### DefaultChannel[%d] = %d\n",iProto,(*p_DefaultChannel)[iProto]);
	if((*p_DefaultChannel)[iProto] > 0)
		my_sprintf(Message,"Force to MIDI channel %ld",(long)(*p_DefaultChannel)[iProto]);
	else if((*p_DefaultChannel)[iProto] == 0) my_sprintf(Message,"Force to current MIDI channel");
		else my_sprintf(Message,"Never change MIDI channels");
	// c2pstrcpy(label, Message);
	x = p_frame->right - 4 - strlen(line);
	/* move_to(x,p_frame->bottom - (3 * htext));
	fill_text(label); */

	// Object type
	if(!((*p_Type)[iProto] & 1) && (*p_MIDIsize)[iProto] > ZERO) {
	//	stroke_style(&Red);
		my_sprintf(Message,"MIDI sequence is INACTIVE");
	//	c2pstrcpy(label, Message);
		x = p_frame->right - 4 - strlen(line);
	/*	move_to(x,p_frame->bottom - htext - htext);
		fill_text(label);
		stroke_style(&Black); */
		}

	QUIT:
	r = (*p_frame);
	/* TextFont(oldfont); TextSize(oldsize);
	ClosePicture();
	DrawPicture(p_Picture[1],&r);
	ValidWindowRect(Window[w], &r); */
	if(Npicture < 2) Npicture = 2;
	/* GetWindowPortBounds(Window[w], &r);
	ClipRect(&r);
	if(saveport != NULL) SetPort(saveport);
	else BPPrintMessage(0,odError,"=> Err DrawPrototype(). saveport == NULL"); */
	return(rep);
	}

static long StreakDate(long i,unsigned long imax,double lastperiod,Milliseconds **p_delta) {
	// Date of time streak 'i', in milliseconds. Beyond 'imax', the end of the phase diagram, it is extrapolated with 'lastperiod'. 2026-11-14
	long j,t;
	j = i;
	if(j > (long) imax) j = imax;
	t = (*p_T)[j] / CorrectionFactor + (i - j) * lastperiod;
	if(p_delta != NULL) t += (*p_delta)[j];
	return t;
	}

static long TbPixel(Milliseconds date,double p,char* type) {
	// 2026-11-26 Horizontal position of a tick or beat of the time base, rounded as notes are on the pianoroll (DrawPianoNote())
	// and truncated as objects are on the object graph (DrawItem()), so that a tick at the date of a note is drawn at its start - by Claude
	if(type != NULL && strcmp(type,"pianoroll") == 0) return(Round(date * p));
	return((long)((date * GraphicScaleP) / GraphicScaleQ / 10));
	}

int DrawItemBackground(Rect *p_r,unsigned long imax,int htext,int hrect,int leftoffset,
	int interruptok,Milliseconds **p_delta,long *p_yruler,int topoffset,int *p_overflow,char* type) {
	int result;
	double x,xscale,p,rr,period,shift,lastperiod;
	long i,j,k,t1,t2,y,tmem1,tmem2,tmem3,xmax,xleft,ymax,y_curr;
	int ntbticks,*tbupper;
	Milliseconds *tbdate,tbend;
	char line[BOLSIZE+5],showsmalldivisions,line_image[200];
	Str255 label;

	if(!ShowGraphic) return OK;
	shift = 0.;
	if(strcmp(type,"pianoroll") == 0) shift = 0.; // Later we'll take care of this  2024-05-10
	else {
		if(Improvize || PlayAllChunks) {
			shift = (double) (PianorollShift - MIDIsetUpTime);
			}
		}
	if(strcmp(type,"pianoroll") != 0 && (Improvize || PlayAllChunks) && (ShowPianoRoll))
	// ShowPianoRoll, because if no pianoroll has been drawn, the value of shift is incorrect.
		CreateImageFile(shift/1000.);
	else CreateImageFile(-1.);  // Later we can use it
	if(imagePtr == NULL) {
		ShowGraphic = FALSE;
		return OK;
		}
	if(Panic) return ABORT;
	result = OK;
	pen_size(1,0);
	text_style(htext,"arial");
	ymax = p_r->bottom;
	if(ymax > 16300) ymax = p_r->bottom = 16300;
	if(HeightMax < 32000) HeightMax = 2 * ymax + 20;
	if(HeightMax > 32000) {
		BPPrintMessage(0,odInfo,"\nImage height %d was too large: it has been cropped to 32000\n",HeightMax);
		HeightMax = ymax = 32000;
		ymax = (HeightMax - 20) / 2;
		p_r->bottom = ymax;
		}

	// Draw scale ruler
	x = 5. * ((double) GraphicScaleQ) / GraphicScaleP;	// Duration on 500 pixels
	xscale = 1.;
	if(x >= 10.) {
		while(x > 10.) {
			x = x / 10.; xscale = xscale * 10.;
			}
		}
	else {
		while(x < 1.) {
			x = x * 10.; xscale = xscale / 10.;
			}
		}
	xmax = p_r->right;
	if(xmax < 40 || xmax > max_coordinate) xmax = max_coordinate;
	if(leftoffset < 0) {
		xmax -= (hrect * leftoffset);
		}

	if(trace_graphic) 
		BPPrintMessage(0,odInfo,"DrawItemBackground() imax = %ld, xmax = %ld\n",(long)imax,(long)xmax);

	if(Nature_of_time == SMOOTH) while(imax > 1L && (*p_T)[imax] == ZERO) imax--;
	t2 = ((double)(*p_T)[imax] * GraphicScaleP) / GraphicScaleQ / 10. + leftoffset;

	// Left margin of the image. The ruler is extended to it when dates are negative (pivot or pre-roll)
	if(strcmp(type,"pianoroll") == 0) xleft = 13 + 30;
	else if(leftoffset > 20) xleft = hrect; // Negative dates, see DrawItem()
	else xleft = leftoffset;
	if(xleft > leftoffset) xleft = leftoffset;
	if(xleft < 0) xleft = 0;

	y = (*p_yruler) = p_r->top + htext + 6;
	pen_size(1,0);
	draw_line(xleft,y,xmax,y,"");
	if(trace_graphic)
		BPPrintMessage(0,odInfo,"leftoffset = %d, xleft = %d, y = %d, xmax = %d\n",leftoffset,xleft,y,xmax);

	p = 50. / x;
	for(i = -1; ; i--) { // Ticks for negative dates
		t1 = leftoffset + (int) Round(i * p);
		if(t1 < xleft) break;
		j = ((i % 10) + 10) % 10;
		if(j == 0) {
			pen_size(4,0);
			draw_line(t1,y,t1,y+6,"");
			}
		else if(j == 5) {
			pen_size(1,0);
			draw_line(t1,y,t1,y+5,"");
			}
		else {
			pen_size(1,0);
			draw_line(t1,y,t1,y+3,"");
			}
		}
	for(i = j = 0; ; i++,j++) {
		t1 = leftoffset + (int) Round(i * p);
		if(t1 > xmax) break;
		switch(j) {
			case 0:
			case 10:
				j = 0;
				pen_size(4,0);
				draw_line(t1,y,t1,y+6,"");
				break;
			case 5:
				pen_size(1,0);
				draw_line(t1,y,t1,y+5,"");
				break;
			default:
				pen_size(1,0);
				draw_line(t1,y,t1,y+3,"");
				break;
			}
		}
	y = p_r->top + htext + 1;
	if(shift == 0.) my_sprintf(line,"0");
	else my_sprintf(line,"%.2fs",shift / 1000.);
	fill_text(line,leftoffset - 6,y);
	k = 10; if((k * p) > 400) k = 1;
	tmem2 = leftoffset - 6; // Left end of label "0"
	for(i = -1; ; i--) { // Labels of negative dates
		if(k == 10) my_sprintf(line,"%.2fs",(double)i * xscale * k / 10. + shift / 1000.);
		if(k == 1) my_sprintf(line,"%.3fs",(double)i * xscale * k / 10. + shift / 1000.);
		t1 = leftoffset + Round(k * i * p) - 14;
		if(t1 < 0 || (t1 + 6) < xleft) break;
		if((t1 + 7 * (long) strlen(line)) < tmem2) {
			fill_text(line,t1,y);
			tmem2 = t1;
			}
		}
	tmem2 = - Infpos;
	for(i = 1; ; i++) {
		if(k == 10) my_sprintf(line,"%.2fs",(double)i * xscale * k / 10. + shift / 1000.);
		if(k == 1) my_sprintf(line,"%.3fs",(double)i * xscale * k / 10. + shift / 1000.);
		t1 = leftoffset + Round(k * i * p) - 10;
		t2 = t1 + 12;
		if(t2 >= xmax) break;
		if(t1 > tmem2) {
			fill_text(line,t1,y);
			tmem2 = t2 + 7 * strlen(line);
			}
		}

	// Draw time streaks
	if(PlayPrototypeOn) goto ENDSTREAKS;
	y = p_r->top + topoffset - hrect;
	xmax -= 40;

	period = Kpress * Pclock * 1000. / Qclock / Ratio;
	period = (period * GraphicScaleP) / GraphicScaleQ / 10;
	if(period < 5) showsmalldivisions = FALSE;
	else showsmalldivisions = TRUE;

	tmem1 = tmem2 = tmem3 = - Infpos;
	p = ((double) GraphicScaleP) / (GraphicScaleQ * 10.);
	stroke_style("blue");
	fill_style("blue");

	// The phase diagram ends at column 'imax', but the sound may last longer, for instance when an object is longer than its time slot. In striated time, streaks are extended up to the right edge of the image with the period of the last column. 2026-11-14
	lastperiod = 0.;
	if(Nature_of_time == STRIATED && imax > 1L && (*p_T)[imax] > (*p_T)[imax-1])
		lastperiod = ((double)(*p_T)[imax] - (*p_T)[imax-1]) / CorrectionFactor;

	// Subdivisional time streaks
	// showsmalldivisions = TRUE;
	for(i=1L,rr=Ratio,k=0; ; i++, rr += Kpress) {
		if(i >= (long) imax && lastperiod <= 0.) break;
		t1 = leftoffset + Round(StreakDate(i,imax,lastperiod,p_delta) * p);
		if(i >= (long) imax && t1 >= xmax) break;
		if(t1 > tmem1 && showsmalldivisions && t1 < xmax) { // 2026-11-26 The first streak was drawn alone when subdivisions are not shown, next to the first beat or tick - by Claude
			pen_size(1,0);
			draw_line(t1,y,t1,ymax,"");
			tmem1 = t1 + 20;
			tmem1 = t1 + 4; // 2022-02-17
			}
		}
	// BPPrintMessage(0,odInfo, "\n\n");

	// Draw horizontal white lines to break time subdivisional time streaks
	pen_size(3,0);
	stroke_style("white");
	for(y_curr = y; y_curr < ymax; y_curr += 6) {
		draw_line(leftoffset,y_curr,xmax,y_curr,"");
		}

	// Major time streaks
	pen_size(1,0);
	stroke_style("blue");
	text_style(10,"arial");
	// 2026-11-25 With a time base (-tb file), the major streaks show its ticks, without numbers (see TimeBase.c)
	// Ticks are played up to the end of the item, including the end of its last notes, not up to the right edge of the image:
	// TimeBaseGraphicTicks() stops at the end given by TimeBaseSetItemEnd(). 2026-11-27 The end of the phase diagram (*p_T)[imax]
	// is not used any more: 'imax' may be the last column of a sequence, and ticks stopped before the last notes (-gr.Visser.Waves)
	tbend = (Milliseconds)((xmax - leftoffset) / p);
	// 2026-11-26 Ticks of the first track (the upper track on timebase.php) are solid lines with a bar on top, like a "T", those of other tracks dashed lines
	if(p > 0. && (ntbticks = TimeBaseGraphicTicks(tbend,&tbdate,&tbupper)) > 0) {
		for(i = 0; i < ntbticks; i++) {
			t1 = leftoffset + TbPixel(tbdate[i],p,type); // 2026-11-26
			if(t1 >= xmax) break;
			if(t1 <= tmem2) continue;
			pen_size(4,0);
			if(tbupper[i]) {
				draw_line(t1,y,t1,ymax,"");
				draw_line(t1 - 2,y,t1 + 2,y,"");
				}
			else draw_line(t1,y,t1,ymax,"dotted");
			tmem2 = t1 + 2; // Ticks of several tracks may be close
			}
		free(tbdate); free(tbupper);
		goto ENDMAJOR;
		}
	// 2026-11-25 Without a time base, beats follow the tempo of the item set by _tempo() at its top level and at the start of the first
	// field of its polymetric expressions, as the ticks of -tb.onebeat (see TimeBaseGraphicBeats()). Up to the right edge of the image.
	if(p > 0. && (ntbticks = TimeBaseGraphicBeats((Milliseconds)((xmax - leftoffset) / p),&tbdate)) > 0) {
		for(i = 0; i < ntbticks; i++) {
			t1 = leftoffset + TbPixel(tbdate[i],p,type); // 2026-11-26
			if(t1 >= xmax) break;
			if(t1 <= tmem2) continue;
			my_sprintf(line,"%ld",(long)(i + StartFromOne));
			if(t1 > tmem3) {
				fill_text(line,t1 - 5,y - 4);
				tmem3 = t1 + 7 * strlen(line);
				}
			pen_size(4,0);
			draw_line(t1,y,t1,ymax,"");
			tmem2 = t1 + 20;
			}
		free(tbdate);
		goto ENDMAJOR;
		}
	for(i=1L,rr=Ratio,k=0; ; i++, rr += Kpress) {
		if(i >= (long) imax && lastperiod <= 0.) break;
		t1 = leftoffset + Round(StreakDate(i,imax,lastperiod,p_delta) * p);
		if(i >= (long) imax && t1 >= xmax) break;
		if(rr >= Ratio) {
			rr -= Ratio;
			if(t1 > tmem2  && t1 < xmax) {
				my_sprintf(line,"%ld",(long)(k + StartFromOne));
				t2 = t1 + 12;
				if(t1 > tmem3) {
					fill_text(line,t1 - 5,y - 4);
					tmem3 = t1 + 7 * strlen(line);
					}
				pen_size(4,0);
				draw_line(t1,y,t1,ymax,"");
				tmem2 = t1 + 20;
				}
			k++;
			}
		}
	ENDMAJOR:
	text_style(htext,"arial");
	stroke_style("black");

	ENDSTREAKS:
	return(result);
	}


int DrawPianoNote(char* type,int key,int chan, Milliseconds timeon, Milliseconds timeoff,
	int leftoffset,int topoffset,int hrect,int minkey,int maxkey,Rect *p_r,double cents_start,double cents_end) {
	// 2026-11-18 'cents_start' and 'cents_end' are the pitchbends (cents) at the start and end of the note. The line goes from one to the other, 3 pixels per 100 cents as between keys - by Claude
	int x1, x2, xlimit, y, y1, y2;
	Rect r;
	char* word;
	int length;

	if(imagePtr == NULL) return OK;
	if(key < 0 || key > 127) {
		BPPrintMessage(0,odError,"=> Err. DrawPianoNote() key = %d\n",key);
		return(OK);
		}
	if(chan < 0 || chan >= MAXCHAN) {
		BPPrintMessage(0,odError,"=> Err. DrawPianoNote() chan = %d\n",chan);
		return(OK);
		}
	// if(stop(0,"DrawPianoNote") != OK) return(ABORT);
	if((rtMIDI || WriteMIDIfile || OutCsound || EventListOn) && !Create_set) {
		timeon -= PianorollShift;
		timeoff -= PianorollShift;
	//	if(ItemNumber < 2) BPPrintMessage(1,odInfo,"@ key = %d, timeon = %ld, timeoff = %ld\n",key,(long)timeon,(long)timeoff);
		}
	else if(Create_set || DisplayItems) {
		timeon -= MIDIsetUpTime;
		timeoff -= MIDIsetUpTime;
		}
	timeon = Round(((double)timeon * GraphicScaleP) / GraphicScaleQ / 10.);
	timeoff = Round(((double)timeoff * GraphicScaleP) / GraphicScaleQ / 10.);
	x1 = p_r->left + leftoffset + timeon;
	// 'topoffset' is that of the note scale + 'hrect' (see PreparePianoroll())
	if(RollUsesScale && key >= minkey && key <= maxkey) y = RollKeyY[key] + topoffset - hrect;
	else y = (maxkey - key - 1) * hrect + topoffset;
	x2 = x1 + timeoff - timeon;
	if((x1 - Lastx2[key]) < 4) {
		x1 += 2; // Separate identical notes when replayed
		}
	length = x2 - x1;
	if(length < 8) {
		x2 += 2; // For out-time objects
		if(strcmp(type,"midi") == 0) x1 -= 1;
		}
	Lastx2[key] = x2;
	y1 = y - (int) floor(0.5 + hrect * cents_start / 100.);
	y2 = y - (int) floor(0.5 + hrect * cents_end / 100.);
	// Don't draw beyond the note scale, whose names are written at its right end (see DrawNoteScale()).
	// This happens when the image width has been cropped.
	xlimit = p_r->right - 28;
	if(x1 >= xlimit) return(OK);
	if(x2 > xlimit) {
		y2 = y1 + (int) floor(0.5 + (double) (y2 - y1) * (xlimit - x1) / (x2 - x1));
		x2 = xlimit;
		}
	pen_size(8,0);
	if(strcmp(type,"midi") == 0) stroke_style("brown");
	else if(strcmp(type,"csound") == 0) {
		stroke_style("green");
	//	return(OK);
		}
	else stroke_style("black");
	draw_line(x1,y1,x2,y2,"");
	if(trace_draw_piano_note) BPPrintMessage(0,odInfo,"Note #%d x1 = %d, x2 = %d,  %s\n",key,(x1 - 42) * 5,(x2 - 42) * 5,type);
	imageHits++;
	return(OK);
	}


static int KeyInScale(int i_scale,int key,int *p_keyclass,double *p_cents) {
	// 2026-11-17 Find the note class of 'key' in the scale and its pitch in cents above the base key, as GetPitchWithScale() does. Return FALSE if the scale doesn't use this key - by Claude
	int keyclass,octave,numgrades,basekey,period;
	double ratio,interval;

	numgrades = (*Scale)[i_scale].numgrades;
	basekey = (*Scale)[i_scale].basekey;
	period = (numgrades <= 12) ? numgrades : (*Scale)[i_scale].numnotes;
	if(numgrades <= 12) keyclass = modulo(key - basekey,period);
	else keyclass = (*((*Scale)[i_scale].keyclass))[modulo(key - basekey,period)];
	octave = (int) floor(((double) key - basekey) / period);
	*p_keyclass = keyclass;
	if(strcmp(*((*(*Scale)[i_scale].notenames)[keyclass]),"•") == 0) return(FALSE);
	ratio = (*((*Scale)[i_scale].tuningratio))[keyclass];
	interval = (*Scale)[i_scale].interval;
	if(ratio <= 0. || interval <= 1.) return(FALSE);
	*p_cents = 1200. * (log2(ratio) + octave * log2(interval));
	return(TRUE);
	}

static void SetRollKeyPositions(int i_scale,int minkey,int maxkey) {
	// 2026-11-17 Fill 'RollKeyY' so that the distance between keys is proportional to their interval in cents - by Claude
	// 2026-11-18 The scale is fixed, 3 pixels per 100 cents as in the conventional pianoroll, so that all pianorolls have the same vertical spacing - by Claude
	int key,keyclass,ok[MAXKEY];
	double cents[MAXKEY],last;

	last = -Infpos;
	for(key = minkey; key <= maxkey; key++) {
		ok[key] = KeyInScale(i_scale,key,&keyclass,&cents[key]);
		if(ok[key]) last = cents[key];
		}
	if(last == -Infpos) { // No pitch found: same spacing for all keys
		for(key = minkey; key <= maxkey; key++) cents[key] = 100. * key;
		}
	else {
		// A key not used by the scale gets the pitch of the key below it, or of the first key used
		last = -Infpos;
		for(key = minkey; key <= maxkey; key++) {
			if(ok[key]) last = cents[key];
			else cents[key] = last;
			}
		for(key = maxkey; key >= minkey; key--) {
			if(cents[key] > -Infpos) last = cents[key];
			else cents[key] = last;
			}
		}
	for(key = minkey; key <= maxkey; key++)
		RollKeyY[key] = (int) floor(0.5 + 0.03 * (cents[maxkey] - cents[key]));
	RollUsesScale = TRUE;
	}

static int ScalePeriod(int i_scale) {
	// Number of keys in a period of the scale (e.g. 12 in an octave)
	if((*Scale)[i_scale].numgrades <= 12) return((*Scale)[i_scale].numgrades);
	return((*Scale)[i_scale].numnotes);
	}

static int ScaleMiddleKey(int i_scale) {
	// 2026-11-18 Return the number of keys between the base note of the scale and its middle note, the key used by the scale whose pitch is closest to half the period in cents (e.g. 6 for F# in an octave). Of two keys at the same distance, the lower one is taken - by Claude
	int i,basekey,period,keyclass,best;
	double cents,half,dist,bestdist;

	basekey = (*Scale)[i_scale].basekey;
	period = ScalePeriod(i_scale);
	half = 600. * log2((*Scale)[i_scale].interval);
	best = period / 2;
	bestdist = Infpos;
	for(i = 1; i < period; i++) {
		if(!KeyInScale(i_scale,basekey + i,&keyclass,&cents)) continue;
		dist = fabs(cents - half);
		if(dist < bestdist - 0.5) {
			bestdist = dist; best = i;
			}
		}
	return(best);
	}

int PianorollScale(long kmax) {
	// 2026-11-17 Return the index of the tonal scale of the notes of the item, if they all use the same one and it names its notes, otherwise 0 - by Claude
	int j,i_scale,this_scale,i_note,named;
	long k;

	if(Scale == NULL || NumberScales < 1) return(0);
	i_scale = 0;
	for(k = 2; k <= kmax; k++) {
		j = (*p_Instance)[k].object;
		if(j < 0) j = -j;
		if(j < 16384 && (j < 2 || j >= Jbol)) continue;
		this_scale = FindScale((*p_Instance)[k].scale);
		if(this_scale < 1 || this_scale > NumberScales) continue;
		if(i_scale == 0) i_scale = this_scale;
		else if(this_scale != i_scale) return(0); // Several scales: their key numbers don't name the same notes
		}
	if(i_scale == 0) return(0);
	// Scales whose notes are all named "•" use the note convention
	named = FALSE;
	for(i_note = 0; i_note < (*Scale)[i_scale].numgrades; i_note++) {
		if(strcmp(*((*(*Scale)[i_scale].notenames)[i_note]),"•") != 0) {
			named = TRUE; break;
			}
		}
	if(!named) return(0);
	return(i_scale);
	}

int DrawNoteScale(Rect* p_r,int w,int i_scale,int minkey,int maxkey,int hrect,int leftoffset,int topoffset) {
	int y,key,xmin,xmax,period,middle,offset;
	char line[MAXLIN];

	if(imagePtr == NULL) return OK;
	pen_size(2,0);
	xmin = p_r->left + 41;
	xmax = p_r->right - 28;
	if(leftoffset < 0) xmax -= (hrect * (leftoffset - 1));
	if(i_scale > 0) {
		// 2026-11-18 Only the base note of the scale (e.g. 'C4', 'sa_4') and its middle note (e.g. 'F#4') are named, with the colours of the conventional pianoroll. Keys are placed according to their pitch in cents (see SetRollKeyPositions()) - by Claude
		period = ScalePeriod(i_scale);
		middle = ScaleMiddleKey(i_scale);
		text_style(11,"arial");
		for(key = minkey; key <= maxkey; key++) {
			offset = modulo(key - (*Scale)[i_scale].basekey,period);
			if(offset == 0) {
				stroke_style("rgb(0,117,117)");
				fill_style("black");
				}
			else if(offset == middle) {
				stroke_style("rgb(186,186,0)");
				fill_style("rgb(186,186,0)");
				}
			else continue;
			if(RollUsesScale) y = RollKeyY[key] + topoffset;
			else y = (maxkey - key) * hrect + topoffset;
			PrintThisNote(i_scale,key,0,-1,line);
			// Names "key#NN" carry no octave number, so the octave above 'key#60' would also be 'key#60'
			if(strncmp(line,"key#",4) == 0 && isdigit(line[4])) my_sprintf(line,"key#%d",key);
			fill_text(line,5,y + 3);
			fill_text(line,xmax + 5,y + 3);
			draw_line(xmin,y,xmax,y,"");
			}
		}
	else if(NoteConvention > KEYS) {
		stroke_style("rgb(186,186,0)");
		fill_style("rgb(186,186,0)");
		for(key=6; key < 128; key+=2) {
			if(key < minkey || key > maxkey) continue;
			y = (maxkey - key) * hrect + topoffset;
			PrintThisNote(-1,key,0,-1,line);
			draw_line(xmin,y,xmax,y,"");
			}
		}
	else {
		stroke_style("rgb(0,117,117)");
		fill_style("black");
		text_style(11,"arial");
		for(key=0; key < 128; key+=12) {
			if(key < minkey || key > maxkey) continue;
			y = (maxkey - key) * hrect + topoffset;
			PrintThisNote(-1,key,0,-1,line);
			fill_text(line,5,y + 3);
			fill_text(line,xmax+ 5,y + 3);
			draw_line(xmin,y,xmax,y,"");
			}
		stroke_style("rgb(186,186,0)");
		fill_style("rgb(186,186,0)");
		for(key=6; key < 128; key+=12) {
			if(key < minkey || key > maxkey) continue;
			y = (maxkey - key) * hrect + topoffset;
			PrintThisNote(-1,key,0,-1,line);
			fill_text(line,5,y + 3);
			fill_text(line,xmax + 5,y + 3);
			draw_line(xmin,y,xmax,y,"");
			}
		}
	text_style(12,"arial");
	stroke_style("black");
	fill_style("black");
	return(OK);
	}

// ------- GRAPHIC CONVERSION -------

void begin_path() {
	char line[100];
	if(strcmp(graphic_scheme,"canvas") == 0) {
		my_sprintf(line,"ctx.beginPath();\n");
		fputs(line,imagePtr);
		imageHits++;
		}
	}

void end_path() {
	char line[100];
	if(strcmp(graphic_scheme,"canvas") == 0) {
		my_sprintf(line,"ctx.stroke();\n");
		fputs(line,imagePtr);
		imageHits++;
		}
	}
	
void move_to(int x,int y) {
	char line[100];
	if(x >= 0 && x <= max_coordinate && y >= 0 && y <= max_coordinate) {
		if(strcmp(graphic_scheme,"canvas") == 0) {
			my_sprintf(line,"ctx.moveTo(%ld,%ld);\n",(long)resize * x,(long)resize * y);
			fputs(line,imagePtr);
			imageHits++;
			}
		}
	}

void line_to(int x,int y) {
	char line[100];
	if(x < 0 || x > max_coordinate) x = max_coordinate;
	if(y < 0 || y > max_coordinate) y = max_coordinate;
	if(x >= 0 && x <= max_coordinate && y >= 0 && y <= max_coordinate) {
		if(strcmp(graphic_scheme,"canvas") == 0) {
			my_sprintf(line,"ctx.lineTo(%ld,%ld);\n",(long)resize * x,(long)resize * y);
			fputs(line,imagePtr);
			imageHits++;
			}
		}
	}

void draw_line(int x1,int y1,int x2,int y2,char* style) { 
	char line[200];
	if((x2 < 0 || x2 > max_coordinate) && y1 == y2) x2 = max_coordinate;
	if((y2 < 0 || y2 > max_coordinate) && x1 == x2) y2 = max_coordinate;
	if(x1 >= 0 && x1 <= max_coordinate && y1 >= 0 && y1 <= max_coordinate && x2 >= 0 && x2 <= max_coordinate && y2 >= 0 && y2 <= max_coordinate) {
		if(strcmp(graphic_scheme,"canvas") == 0) {
			if(strcmp(style,"dotted") == 0) // 2026-11-26 Ticks of the time base not in its first track: short segments - by Claude
				my_sprintf(line,"ctx.beginPath();\nctx.setLineDash([16,10]);\nctx.moveTo(%ld,%ld);\nctx.lineTo(%ld,%ld);\nctx.stroke();\nctx.setLineDash([]);\n",(long)resize * x1,(long)resize * y1,(long)resize * x2,(long)resize * y2);
			else if(strcmp(style,"round") == 0)
				my_sprintf(line,"ctx.beginPath();\nctx.lineCap = \"round\";\nctx.moveTo(%ld,%ld);\nctx.lineTo(%ld,%ld);\nctx.stroke();\n",(long)resize * x1,(long)resize * y1,(long)resize * x2,(long)resize * y2);
			else
				my_sprintf(line,"ctx.beginPath();\nctx.moveTo(%ld,%ld);\nctx.lineTo(%ld,%ld);\nctx.stroke();\n",(long)resize * x1,(long)resize * y1,(long)resize * x2,(long)resize * y2);
			fputs(line,imagePtr);
			imageHits++;
			}
		}
	}
	
void pen_size(int x,int y) {
	char line[100];
	float ratio;
	if(strcmp(graphic_scheme,"canvas") == 0) {
		ratio = (float) x + (0.1 * (float) y);
		my_sprintf(line,"ctx.lineWidth = %ld;\n",(long)ratio);
		fputs(line,imagePtr);
		}
	}

void stroke_style(char* color) {
	char line[100];
	if(strcmp(graphic_scheme,"canvas") == 0) {
		my_sprintf(line,"ctx.strokeStyle = '%s';\n",color);
		fputs(line,imagePtr);
		imageHits++;
		}
	}
	
void fill_style(char* color) {
	char line[100];
	if(strcmp(graphic_scheme,"canvas") == 0) {
		my_sprintf(line,"ctx.fillStyle = '%s';\n",color);
		fputs(line,imagePtr);
		imageHits++;
		}
	}

void stroke_text(char* txt,int x,int y) {
	char line[500];
	if(x >= 0 && x <= max_coordinate && y >= 0 && y <= max_coordinate) {
		if(strcmp(graphic_scheme,"canvas") == 0) {
			my_sprintf(line,"ctx.strokeText('%s',%ld,%ld);\n",txt,(long)resize * x,(long)resize * y);
			fputs(line,imagePtr);
			imageHits++;
			}
		}
	}

void fill_text(char* txt,int x,int y) {
	char line[500];
	if(x >= 0 && x <= max_coordinate && y >= 0 && y <= max_coordinate) {
		if(trace_graphic) BPPrintMessage(0,odInfo,"text = %s\n",txt);
		if(strcmp(graphic_scheme,"canvas") == 0) {
			my_sprintf(line,"ctx.fillText(\"%s\",%ld,%ld);\n",txt,(long)resize * x,(long)resize * y);
			fputs(line,imagePtr);
			imageHits++;
			}
		}
	}
	
void stroke_rect(Rect* p_r) {
	char line[100];
	int x1,x2,y1,y2,w,h;
	if(p_r->left <= max_coordinate && p_r->right <= max_coordinate && p_r->top <= max_coordinate && p_r->bottom <= max_coordinate) {
		if(strcmp(graphic_scheme,"canvas") == 0) {
			x1 = resize * p_r->left;
			x2 = resize * p_r->right;
			y1 = resize * p_r->top;
			y2 = resize * p_r->bottom;
			w = x2 - x1;
			h = y2 - y1;
			if(x1 >= 0 && y1 >= 0) {
				my_sprintf(line,"ctx.strokeRect(%ld,%ld,%ld,%ld);\n",(long)x1,(long)y1,(long)w,(long)h);
				fputs(line,imagePtr);
				imageHits++;
				}
			}
		}
	}
		
void fill_rect(Rect* p_r,char* color) {
	char line[100];
	int x1,x2,y1,y2,w,h;
	if(p_r->left <= max_coordinate && p_r->right <= max_coordinate && p_r->top <= max_coordinate && p_r->bottom <= max_coordinate) {
		if(strcmp(graphic_scheme,"canvas") == 0) {
			x1 = resize * p_r->left;
			x2 = resize * p_r->right;
			y1 = resize * p_r->top;
			y2 = resize * p_r->bottom;
			w = x2 - x1;
			h = y2 - y1;
			if(x1 >= 0 && y1 >= 0) {
				my_sprintf(line,"ctx.fillStyle = '%s';\n",color);
				fputs(line,imagePtr);
				my_sprintf(line,"ctx.fillRect(%ld,%ld,%ld,%ld);\n",(long)x1,(long)y1,(long)w,(long)h);
				fputs(line,imagePtr);
				my_sprintf(line,"ctx.fillStyle = 'black';\n");
				fputs(line,imagePtr);
				imageHits++;
				}
			}
		}
	}


long LastNoteOffTime(int j) {
	// 2026-11-15 Date (ms, not dilated) of the last NoteOff of MIDI sound-object 'j', counted from the start of its stream,
	// or -1 if it has no note or no event after that NoteOff. Same scan as in CheckConsistency() - added by Claude
	long i,t,toff,ton;
	int k;
	if(j < 2 || j >= Jbol || pp_MIDIcode == NULL || (*pp_MIDIcode)[j] == NULL || (*p_MIDIsize)[j] < 3) return(-1L);
	toff = ton = -1L;
	for(i = t = ZERO; i < (*p_MIDIsize)[j] - 2; i++) {
		t += (*((*pp_MIDIcode)[j]))[i].time;
		k = (*((*pp_MIDIcode)[j]))[i].byte;
		if((NoteOn <= k && k < NoteOn + 16 && (*((*pp_MIDIcode)[j]))[i+2].byte == 0)
				|| (NoteOff <= k && k < NoteOff + 16))
			toff = t;
		if(NoteOn <= k && k < NoteOn + 16 && (*((*pp_MIDIcode)[j]))[i+2].byte > 0 && ton < ZERO) ton = t;
		}
	if(ton < ZERO || toff < ZERO) return(-1L);
	for(; i < (*p_MIDIsize)[j]; i++) t += (*((*pp_MIDIcode)[j]))[i].time;
	if(t <= toff) return(-1L); // Nothing after the last NoteOff
	return(toff);
	}

void fill_rect_hatched(Rect* p_r, char* color) {
	fill_rect_hatched_style(p_r,color,"Cyan",FALSE);
	}

void fill_rect_hatched_style(Rect* p_r, char* color, char* linecolor, int backward) {
	// 2026-11-15 'linecolor' and 'backward' (lines going down to the right) added for the end of objects after their last NoteOff - by Claude
	char line[200];
	int x1, x2, y1, y2, w, h;
	int spacing = resize * 4;   // distance between hatch lines
	if(p_r->left <= max_coordinate &&
	   p_r->right <= max_coordinate &&
	   p_r->top <= max_coordinate &&
	   p_r->bottom <= max_coordinate) {

		if(strcmp(graphic_scheme, "canvas") == 0) {
			x1 = resize * p_r->left;
			x2 = resize * p_r->right;
			y1 = resize * p_r->top;
			y2 = resize * p_r->bottom;
			w = x2 - x1;
			h = y2 - y1;

			if(x1 >= 0 && y1 >= 0) {
				// Fill rectangle with base color
				my_sprintf(line, "ctx.fillStyle = '%s';\n", color);
				fputs(line, imagePtr);

				my_sprintf(line, "ctx.fillRect(%ld,%ld,%ld,%ld);\n",
					(long)x1, (long)y1, (long)w, (long)h);
				fputs(line, imagePtr);

				// Clip to rectangle so hatch stays inside
				fputs("ctx.save();\n", imagePtr);
				my_sprintf(line, "ctx.beginPath(); ctx.rect(%ld,%ld,%ld,%ld); ctx.clip();\n",
					(long)x1, (long)y1, (long)w, (long)h);
				fputs(line, imagePtr);

				// White hatch lines at 45 degrees
				my_sprintf(line, "ctx.strokeStyle = '%s';\n", linecolor);
				fputs(line, imagePtr);
				fputs("ctx.lineWidth = 2;\n", imagePtr);

				for(int i = -h; i < w; i += spacing) {
					if(backward)
						my_sprintf(line,
							"ctx.beginPath(); ctx.moveTo(%ld,%ld); ctx.lineTo(%ld,%ld); ctx.stroke();\n",
							(long)(x1 + i),     (long)y1,
							(long)(x1 + i + h), (long)y2);
					else
						my_sprintf(line,
							"ctx.beginPath(); ctx.moveTo(%ld,%ld); ctx.lineTo(%ld,%ld); ctx.stroke();\n",
							(long)(x1 + i),     (long)y2,
							(long)(x1 + i + h), (long)y1);
					fputs(line, imagePtr);
					}

				fputs("ctx.restore();\n", imagePtr);

				// Restore default fill color if needed
				fputs("ctx.fillStyle = 'black';\n", imagePtr);

				imageHits++;
				}
			}
		}
	}

void text_style(int size,char* font) {
	char line[100];
	if(strcmp(graphic_scheme,"canvas") == 0) {
		my_sprintf(line,"ctx.font = \"%ldpx %s\";\n",(long)(resize *size),font);
		fputs(line,imagePtr);
		}
	}

void erase_rect(Rect* p_r) {
	char line[200];
	int x1,x2,y1,y2;
	if(p_r->left <= max_coordinate && p_r->right <= max_coordinate && p_r->top <= max_coordinate && p_r->bottom <= max_coordinate) {
		if(strcmp(graphic_scheme,"canvas") == 0) {
			x1 = resize * p_r->left;
			x2 = resize * p_r->right;
			y1 = resize * p_r->top;
			y2 = resize * p_r->bottom;
			if(x1 >= 0 && x2 >= 0 && y1 >= 0 && y2 >= 0) {
				my_sprintf(line,"ctx.fillStyle = 'white';\nctx.fillRect(%ld,%ld,%ld,%ld);\nctx.fillStyle = 'black';\n",(long)x1,(long)y1,(long)(x2 - x1),(long)(y2 - y1));
				fputs(line,imagePtr);
				}
			}
		}
	}

void resize_rect(Rect* p_r,int w,int h) {
	if((p_r->right - p_r->left) > (-2 * w)) {
		p_r->left = p_r->left - w;
		p_r->right = p_r->right + w;
		}
	if((p_r->bottom - p_r->top) > (-2 * h)) {
		p_r->top = p_r->top - h;
		p_r->bottom = p_r->bottom + h;
		}
	}

// Comments "// note N" in this part refer to the numbered notes of the technical description of this algorithm: https://bolprocessor.org/tech-analysis-of-makesound/
// note 5
int PreparePianoroll(long kmax,int cswrite,long *p_tmin,long *p_tmax,unsigned long imaxstreak,Milliseconds **p_delta,PianoRoll *p_roll,int *p_overflow) {
	// Compute the limits in time and pitch of the pianoroll of the item, then draw its background and note scale.
	// '*p_tmin' and '*p_tmax' are the limits in time (ms), updated to those of the pianoroll.
	// Moved from MakeSound() (2026-11-13)
	int j,k,key,minkey,maxkey,trans,objectchannel,c0,c1,htext,hrect,leftoffset,topoffset,instr_index,result,w,i_scale,basekey,period,middle;
	long i,tmin,tmax,the_end,endxmax,endymax,yruler;
	double beta,postroll,pivotloc,howmuch;
	Rect graphrect;

	w = wGraphic;
	result = OK;
	howmuch = 0.;
	minkey = 127; maxkey = 0;
	tmin = *p_tmin;
	tmax = ZERO;
	for(k = 2; k <= kmax; k++) {
		j = (*p_Instance)[k].object;
		if(j < 0) j = -j;
		// 2026-11-13: 'pivotloc' was not reset for simple notes and time patterns, so they inherited the pivot of the previous sound-object - fixed by Claude
		postroll = pivotloc = 0.;
		if(j > 1 && j < Jbol) {
			beta = (*p_Instance)[k].beta;
			postroll = ObjectPostRoll(j,beta);
			pivotloc = ObjectPivot(j,beta);
			}
		the_end = (*p_Instance)[k].endtime;
		if(postroll > 0.) the_end += (long) postroll;
		if(pivotloc < 0.) the_end -= (long) pivotloc;
		if(tmax < the_end) tmax = the_end;
		trans = (*p_Instance)[k].transposition;
		objectchannel = 0; // OK for pianoroll
		if(j < 16384) { // Sound-object
			if(j < 2 || j >= Jbol) continue;
			// Keys of the NoteOns in its MIDI codes
			for(i = 0; i < (*p_MIDIsize)[j]; i++) {
				c0 = (*((*pp_MIDIcode)[j]))[i].byte;
				if(c0 < NoteOff) continue;
				MIDIchannel(cswrite,j,objectchannel,&c0);
				if(ThreeByteChannelEvent(c0)) {
					if(c0 == NoteOn) {
						c1 = (*((*pp_MIDIcode)[j]))[i+1].byte;	// key number
						TransposeAndExpand(k,&c1,trans);
						key = MapThisKey(c1,howmuch,(*p_Instance)[k].mapmode,&((*p_Instance)[k].map0),&((*p_Instance)[k].map1));
						if(key < minkey) minkey = key;
						if(key > maxkey) maxkey = key;
						}
					i += 2;
					}
				else if(ThreeByteEvent(c0)) i += 2;
				else if(TwoByteEvent(c0)) i += 1;
				else i += 3;
				}
			// Keys of the events in its Csound score
			if(PlayCsoundLine(cswrite,j)) {
				for(i = 0; i < (*p_CsoundSize)[j]; i++) {
					ThisInstrument(cswrite,k,i,&instr_index);
					key = CsoundPitchToKey((*((*((*pp_CsoundScore)[j]))[i].h_param))[0],(*p_CsPitchFormat)[instr_index]);
					if(key < minkey) minkey = key;
					if(key > maxkey) maxkey = key;
					}
				}
			}
		else { // Simple note
			key = GoodKey(j);
			TransposeAndExpand(k,&key,trans);
			key = MapThisKey(key,howmuch,(*p_Instance)[k].mapmode,&((*p_Instance)[k].map0),&((*p_Instance)[k].map1));
			if(key < minkey) minkey = key;
			if(key > maxkey) maxkey = key;
			}
		}
	hrect = 3;
	htext = 14;
	// 2026-11-17 If the notes of the item belong to a tonal scale, keys are placed according to their pitch in cents - by Claude
	// 2026-11-18 The range extends to the base or middle notes of the scale around the notes, as it extends to C or F# in the conventional pianoroll - by Claude
	i_scale = PianorollScale(kmax);
	if(i_scale > 0 && minkey <= maxkey) {
		basekey = (*Scale)[i_scale].basekey;
		period = ScalePeriod(i_scale);
		middle = ScaleMiddleKey(i_scale);
		key = basekey + period * (int) floor(((double) minkey - basekey) / period);
		if(minkey >= key + middle) key += middle;
		minkey = key;
		key = basekey + period * (int) ceil(((double) maxkey - basekey) / period);
		if(maxkey <= key - period + middle) key = key - period + middle;
		if(key <= minkey) key = minkey + middle;
		maxkey = key;
		if(minkey < 0) minkey = 0;
		if(maxkey > 127) maxkey = 127;
		SetRollKeyPositions(i_scale,minkey,maxkey);
		}
	else {
		RollUsesScale = FALSE;
		i_scale = 0;
		minkey = (minkey / 6) * 6;
		maxkey = 6 + ((maxkey / 6) * 6);
		if(minkey > maxkey)  minkey = maxkey = 60;
		}
	// Start the pianoroll at date 0, or earlier if a pivot or a pre-roll creates negative dates.
	// Starting at a positive 'tmin' would make 'leftoffset' negative and hide the ruler.
	if(tmin > ZERO) tmin = ZERO;
	leftoffset = 13 + 30 - (tmin * GraphicScaleP) / GraphicScaleQ / 10;
	topoffset = (3 * htext) + 6;
	tmax = tmin + Nplay * (tmax - tmin);
	endxmax = 50 + 13 + 30 + ((tmax - tmin) * GraphicScaleP) / GraphicScaleQ / 10;
	if(endxmax < 100) endxmax = 100;
	if(RollUsesScale) endymax = topoffset + RollKeyY[minkey] + 10;
	else endymax = topoffset + ((maxkey - minkey) * hrect) + 10;
	// 2026-11-15 Finalize the previous image before changing WidthMax (see DrawItem()) - fixed by Claude
	if(ShowGraphic && imagePtr != NULL) EndImageFile();
	if(WidthMax < 32000 && WidthMax < (2 * endxmax + 40)) WidthMax = 2 * endxmax + 40;
	if(WidthMax > 32000) {
		BPPrintMessage(0,odInfo,"\nImage width %d was too large: it has been cropped to 32000\n",WidthMax);
		WidthMax = endxmax = 32000;
		}
	endxmax = (WidthMax - 40) / 2;
	graphrect.top = graphrect.left = 0;
	graphrect.bottom = graphrect.top + endymax;
	graphrect.right = graphrect.left + endxmax;

	*p_tmin = tmin;
	*p_tmax = tmax;
	p_roll->leftoffset = p_roll->noteoffset = leftoffset;
	p_roll->hrect = hrect;
	p_roll->minkey = minkey;
	p_roll->maxkey = maxkey;
	p_roll->scale = i_scale;
	p_roll->topoffset = topoffset;

	if(ShowGraphic) {
		// The background (ruler and time streaks) keeps the layout of the default key height 3
		result = DrawItemBackground(&graphrect,imaxstreak,htext,3,leftoffset,NO,p_delta,&yruler,topoffset,p_overflow,"pianoroll");
		p_roll->graphrect = graphrect;
		if(result != OK || *p_overflow) return(result);
		DrawNoteScale(&graphrect,w,i_scale,minkey,maxkey,hrect,leftoffset,topoffset);
		}
	p_roll->graphrect = graphrect;
	// DrawPianoNote() draws key 'key' at (maxkey - key - 1) * hrect + topoffset, so this puts it on the line of its key
	p_roll->topoffset = topoffset + hrect;
	Hmin[w] = Hmax[w] = 0;
	Hzero[w] = Vzero[w] = 0;
	Vmin[w] = Vmax[w] = 0;
	return(result);
	}

// note 5
int CsoundPitchToKey(double pitch,int format) {
	// Convert the pitch field (p4) of a Csound score line to a key number for the pianoroll
	int octave,pitchclass;
	double deltakey;

	switch(format) {
		case OPPC:
			octave = MyInt(pitch);
			pitchclass = MyInt(100. * (pitch - octave));
			deltakey = 12. * (octave - 3.) + pitchclass;
			break;
		case OPD:
			deltakey = (pitch - 3.) * 12.;
			break;
		case CPS:
		default:
			deltakey = (C4key + 9.) + 12. * (log(pitch/A4freq) / log(2.));
			break;
		}
	return MyInt(deltakey);
	}
