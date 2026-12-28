#include "defs.h"
#include <string.h>
#include <limits.h>
#include "threads.h"
#include "search_control.h"


/* Sample current-search TT entries, reported in UCI permille (0..1000). */
static int HashFull(const S_HASHTABLE *table) {
 if(!table->pTable || table->numEntries<=0) return 0;
 int samples=table->numEntries<1000?table->numEntries:1000,used=0;
 for(int i=0;i<samples;i++) {
  S_HASHENTRY snapshot=ReadHashEntry(table,i);
  const S_HASHENTRY *entry=&snapshot;
  if(entry->depth>0 && entry->generation==table->generation) used++;
 }
 return used*1000/samples;
}
static void PublishSearch(S_SEARCHINFO *info) {
 if(!info->control) return;
 SearchControlPublish(info->control,info->nodes-info->publishedNodes);
 SearchControlTbPublish(info->control,info->tbHits-info->publishedTb);
 info->publishedNodes=info->nodes;info->publishedTb=info->tbHits;
}
static void CheckUp(S_SEARCHINFO *info) {
 if(!info->helper) {
  if(info->timeset && GetTimeMs() >= info->stoptime) info->stopped=TRUE;
  ReadInput(info);
 }
 if(info->control) {
  PublishSearch(info);
  if(!info->helper) SearchControlDeadline(info->control,info->timeset?info->stoptime:0);
  if(info->stopped) SearchControlStop(info->control);
  if(SearchControlStopped(info->control,GetTimeMs())) info->stopped=TRUE;
 }
}
static void PickNextMove(int n,S_MOVELIST *list) {
 int best=n;
 for(int i=n+1;i<list->count;i++) if(list->moves[i].score>list->moves[best].score) best=i;
 S_MOVE tmp=list->moves[n];list->moves[n]=list->moves[best];list->moves[best]=tmp;
}
static int IsRepetition(const S_BOARD *pos) {
 U64 key=RepetitionKey(pos);
 int first=pos->hisPly-pos->fiftyMove;
 if(first<0) first=0;
 for(int i=pos->hisPly-1;i>=first;i--) {
  if(pos->history[i].move==NOMOVE) break; /* Never cross a synthetic null move. */
  if(pos->history[i].posKey==key) return TRUE;
 }
 return FALSE;
}
static void ClearForSearch(S_BOARD *pos,S_SEARCHINFO *info) {
 info->options=*EngineOptions;
 info->control=NULL;info->helper=FALSE;info->publishedNodes=info->publishedTb=0;
 /* Keep enough real history for draw claims while reserving search stack space. */
 if(pos->hisPly>=MAXGAMEMOVES-MAXDEPTH) {
  int keep=pos->fiftyMove;if(keep>100) keep=100;if(keep>pos->hisPly) keep=pos->hisPly;
  memmove(pos->history,pos->history+pos->hisPly-keep,(size_t)keep*sizeof pos->history[0]);
  pos->hisPly=keep;
  /* Reindexed history no longer corresponds to saved accumulators. */
  for(int i=0;i<MAXDEPTH;i++) pos->nnUndo[i].historyIndex=-1;
 }
 memset(info->state.counterMoves,0,sizeof info->state.counterMoves);
 memset(pos->searchHistory,0,sizeof pos->searchHistory);
 memset(pos->searchKillers,0,sizeof pos->searchKillers);
 memset(pos->PvArray,0,sizeof pos->PvArray);
 pos->HashTable->overWrite=pos->HashTable->hit=pos->HashTable->cut=0;
 if(!pos->HashTable->borrowed) pos->HashTable->generation++;
 pos->ply=0;info->stopped=0;info->nodes=0;info->seldepth=0;info->fh=info->fhf=0;info->nullCut=0;
 info->state.rootBestMove=NOMOVE;info->state.singularDepth=0;info->tbHits=0;
}
static int AtLimit(const S_BOARD *pos) {
 return pos->ply>=MAXDEPTH-1 || pos->hisPly>=MAXGAMEMOVES-1;
}
static int DrawScore(S_BOARD *pos,int inCheck) {
 /* Checkmate takes precedence over a draw claim. */
 return inCheck && !HasLegalMove(pos) ? -MATE+pos->ply : 0;
}
/* Score quiet moves before searching: descendants may update info->state.counterMoves. */
static int OrderMoves(S_BOARD *pos,S_MOVELIST *list,int hashMove,const S_SEARCHINFO *info) {
 int deferred=FALSE;
 if(hashMove!=NOMOVE) for(int i=0;i<list->count;i++) {
  if(list->moves[i].move==hashMove) {deferred=TRUE;break;}
 }
 int reply=NOMOVE;
 if(pos->hisPly>0) {
  int prev=pos->history[pos->hisPly-1].move;
  if(prev!=NOMOVE) reply=info->state.counterMoves[pos->pieces[TOSQ(prev)]][TOSQ(prev)];
 }
 for(int i=0;i<list->count;i++) {
  int move=list->moves[i].move;
  list->moves[i].see=INT_MAX;
  if(move==hashMove) list->moves[i].score=2000000;
  else if(PROMOTED(move)) list->moves[i].score=1500000+PieceVal[PROMOTED(move)];
  else if(move&MFLAGCAP) {
   /* Preserve MVV/LVA within each exchange category. */
   if(!deferred) {
    list->moves[i].see=SEE(pos,move);
    if(list->moves[i].see<0) list->moves[i].score-=1500000;
   }
  } else if(move==reply && list->moves[i].score<700000) list->moves[i].score=700000;
 }
 return deferred;
}
/* The hash move has already been selected and swapped into slot zero. Keep
   that exact swap and the original scores to preserve ordering of tied moves. */
static void ScoreRemainingCaptures(S_BOARD *pos,S_MOVELIST *list) {
 for(int i=1;i<list->count;i++) {
  int move=list->moves[i].move;
  if((move&MFLAGCAP) && !PROMOTED(move)) {
   list->moves[i].see=SEE(pos,move);
   if(list->moves[i].see<0) list->moves[i].score-=1500000;
  }
 }
}
static int Quiescence(int alpha,int beta,S_BOARD *pos,S_SEARCHINFO *info) {
 ASSERT(CheckBoard(pos));
 if((info->nodes&255)==0) CheckUp(info);
 if(!info->control && info->nodeLimit>0 && info->nodes>=info->nodeLimit) info->stopped=TRUE;
 if(info->stopped) return 0;
 info->nodes++;
 if(pos->ply>info->seldepth) info->seldepth=pos->ply;
 if(AtLimit(pos)) return EvalPositionForSearch(pos,&info->state.pawnCache,info->options.TaperedEval);
 int inCheck=SqAttacked(pos->KingSq[pos->side],pos->side^1,pos);
 if(IsRepetition(pos) || pos->fiftyMove>=100 || DeadMaterial(pos)) return DrawScore(pos,inCheck);
 if(!inCheck) {
  int stand=EvalPositionForSearch(pos,&info->state.pawnCache,info->options.TaperedEval);
  /* A stand-pat cutoff still needs an explicit stalemate check. */
  if(stand>=beta) return HasLegalMove(pos) ? beta : 0;
  if(stand>alpha) alpha=stand;
 }
 S_MOVELIST list;
 int legal=0;
 if(inCheck) GenerateAllMoves(pos,&list); else GenerateAllCaps(pos,&list);
 int deferred=OrderMoves(pos,&list,ProbePvMove(pos),info);
 for(int i=0;i<list.count;i++) {
  if(i==1 && deferred) ScoreRemainingCaptures(pos,&list);
  PickNextMove(i,&list);
  int move=list.moves[i].move;
  int losing=!inCheck && !PROMOTED(move) && (move&MFLAGCAP) && (list.moves[i].see==INT_MAX?SEE(pos,move):list.moves[i].see)<0;
  if(!MakeMove(pos,move)) continue;
  legal++; /* Even a SEE-pruned capture proves this is not stalemate. */
  int givesCheck=SqAttacked(pos->KingSq[pos->side],pos->side^1,pos);
  if(losing && !givesCheck) {TakeMove(pos);continue;}
  int score=-Quiescence(-beta,-alpha,pos,info);
  TakeMove(pos);
  if(info->stopped) return 0;
  if(score>=beta) return beta;
  if(score>alpha) alpha=score;
 }
 if(!legal) {
  if(inCheck) return -MATE+pos->ply;
  /* Only positions with no legal tactical move need the quiet-move probe. */
  if(!HasLegalMove(pos)) return 0;
 }
 return alpha;
}
static int RootAllowed(const S_SEARCHINFO *info,int move) {
 if(info->restricted) {
  int found=FALSE;
  for(int i=0;i<info->searchMoveCount;i++) if(info->searchMoves[i]==move) found=TRUE;
  if(!found) return FALSE;
 }
 for(int i=0;i<info->excludedCount;i++) if(info->excludedMoves[i]==move) return FALSE;
 return TRUE;
}
enum { SINGULAR_MIN_DEPTH=6, SINGULAR_LIMIT=2 };
static int AlphaBeta(int alpha,int beta,int depth,S_BOARD *pos,S_SEARCHINFO *info,int doNull);

/* Test up to three non-losing captures against a raised threshold.
 * Require both quiescence and a reduced search to agree. Do not store
 * a full-depth TT bound for a speculative cutoff. */
static int ProbCut(S_BOARD *pos,S_SEARCHINFO *info,int depth,int beta,int hashMove) {
 const int target=beta+180;
 S_MOVELIST caps;
 GenerateAllCaps(pos,&caps);
 int deferred=OrderMoves(pos,&caps,hashMove,info);
 int tried=0;
 for(int i=0;i<caps.count && tried<3;i++) {
  if(i==1 && deferred) ScoreRemainingCaptures(pos,&caps);
  PickNextMove(i,&caps);
  int move=caps.moves[i].move;
  if(!(move&MFLAGCAP) || PROMOTED(move)) continue;
  int see=caps.moves[i].see;
  if((see==INT_MAX?SEE(pos,move):see)<0 || !MakeMove(pos,move)) continue;
  tried++;
  int score=-Quiescence(-target,1-target,pos,info);
  if(!info->stopped && score>=target)
   score=-AlphaBeta(-target,1-target,depth-4,pos,info,FALSE);
  TakeMove(pos);
  if(info->stopped) return FALSE;
  if(score>=target) return TRUE;
 }
 return FALSE;
}

/* Slot zero is the selected hash move. Search only the alternatives,
 * starting one ply below this node. This avoids probing or storing a
 * bound for a position with an excluded move. */
static int IsSingular(S_BOARD *pos,S_SEARCHINFO *info,const S_MOVELIST *moves,
                      int deferred,int depth,int bound) {
 S_MOVELIST alternatives=*moves;
 if(deferred) ScoreRemainingCaptures(pos,&alternatives);
 int saved=info->state.singularDepth;
 info->state.singularDepth=SINGULAR_LIMIT; /* No recursive verification. */
 int singular=TRUE;
 for(int i=1;i<alternatives.count;i++) {
  PickNextMove(i,&alternatives);
  if(!MakeMove(pos,alternatives.moves[i].move)) continue;
  int score=-AlphaBeta(-bound,1-bound,depth/2-1,pos,info,FALSE);
  TakeMove(pos);
  if(info->stopped || score>=bound) { singular=FALSE;break; }
 }
 info->state.singularDepth=saved;
 return singular;
}

static int AlphaBeta(int alpha,int beta,int depth,S_BOARD *pos,S_SEARCHINFO *info,int doNull) {
 ASSERT(CheckBoard(pos));
 if(depth<=0) return Quiescence(alpha,beta,pos,info);
 if((info->nodes&255)==0) CheckUp(info);
 if(!info->control && info->nodeLimit>0 && info->nodes>=info->nodeLimit) info->stopped=TRUE;
 if(info->stopped) return 0;
 info->nodes++;
 if(pos->ply>info->seldepth) info->seldepth=pos->ply;
 if(AtLimit(pos)) return EvalPositionForSearch(pos,&info->state.pawnCache,info->options.TaperedEval);
 int inCheck=SqAttacked(pos->KingSq[pos->side],pos->side^1,pos);
 if(pos->ply && (IsRepetition(pos) || pos->fiftyMove>=100 || DeadMaterial(pos))) return DrawScore(pos,inCheck);
 if(inCheck && depth<MAXDEPTH-1) depth++;
 if(depth>MAXDEPTH-1) depth=MAXDEPTH-1;
 int tbScore;
 if(pos->ply && !inCheck && SyzygyWdl(pos,&tbScore,info->options.SyzygyProbeLimit)) {info->tbHits++;return tbScore;}
 int score=-INFINITE,hashMove=NOMOVE;
 int hit=ProbeHashEntry(pos,&hashMove,&score,alpha,beta,depth);
 if(hit && pos->ply) {pos->HashTable->cut++;return score;}
 if(doNull && !inCheck && pos->ply && beta-alpha==1 && pos->bigPce[pos->side]>1 && depth>=4 && pos->fiftyMove<90) {
  MakeNullMove(pos);score=-AlphaBeta(-beta,-beta+1,depth-4,pos,info,FALSE);TakeNullMove(pos);
  if(info->stopped) return 0;
  if(score>=beta && abs(score)<ISMATE) {info->nullCut++;return beta;}
 }
 if(doNull && pos->ply && !inCheck && depth>=5 && beta-alpha==1 &&
    abs(beta)<19000 && pos->fiftyMove<90 && pos->nnCount>7 &&
    info->state.singularDepth<SINGULAR_LIMIT) {
  if(ProbCut(pos,info,depth,beta,hashMove)) return beta;
  if(info->stopped) return 0;
 }
 S_MOVELIST list;GenerateAllMoves(pos,&list);
 int deferred=OrderMoves(pos,&list,hashMove,info);
 int legal=0,oldAlpha=alpha,best=-INFINITE,bestMove=NOMOVE;
 for(int i=0;i<list.count;i++) {
  if(i==1 && deferred) ScoreRemainingCaptures(pos,&list);
  PickNextMove(i,&list);int move=list.moves[i].move;
  if(!pos->ply && !RootAllowed(info,move)) continue;
  int quiet=!(move&(MFLAGCAP|MFLAGPROM));
  int extension=0,bound;
  if(i==0 && depth>=SINGULAR_MIN_DEPTH && pos->ply && !inCheck &&
     info->state.singularDepth<SINGULAR_LIMIT && move==hashMove &&
     SingularBound(pos,move,depth,&bound)) {
   extension=IsSingular(pos,info,&list,deferred,depth,bound);
   if(info->stopped) return 0;
  }
  int killer=move==pos->searchKillers[0][pos->ply] || move==pos->searchKillers[1][pos->ply];
  if(!MakeMove(pos,move)) continue;
  legal++;
  info->state.singularDepth+=extension;
  int childDepth=depth-1+extension,reduced=childDepth;
  int givesCheck=SqAttacked(pos->KingSq[pos->side],pos->side^1,pos);
  if(!inCheck && quiet && !givesCheck && !killer && depth>=3 && legal>=4) {
   reduced-=depth>=6 && legal>=8 ? 2:1;
   if(reduced<1) reduced=1;
  }
  if(legal==1) score=-AlphaBeta(-beta,-alpha,childDepth,pos,info,TRUE);
  else {
   score=-AlphaBeta(-alpha-1,-alpha,reduced,pos,info,TRUE);
   if(!info->stopped && score>alpha && reduced!=childDepth) score=-AlphaBeta(-alpha-1,-alpha,childDepth,pos,info,TRUE);
   if(!info->stopped && score>alpha && score<beta) score=-AlphaBeta(-beta,-alpha,childDepth,pos,info,TRUE);
  }
  info->state.singularDepth-=extension;
  TakeMove(pos);
  if(info->stopped) return 0;
  if(score>best) {best=score;bestMove=move;if(!pos->ply) info->state.rootBestMove=move;}
  if(score>alpha) {
   if(score>=beta) {
    info->fh++;if(legal==1) info->fhf++;
    if(quiet) {
     pos->searchKillers[1][pos->ply]=pos->searchKillers[0][pos->ply];pos->searchKillers[0][pos->ply]=move;
     int *history=&pos->searchHistory[pos->pieces[FROMSQ(move)]][TOSQ(move)];
     int bonus=depth*depth;if(bonus>512) bonus=512;
     *history+=bonus-(*history*bonus)/16384;
     if(pos->hisPly>0) {
      int prev=pos->history[pos->hisPly-1].move;
      if(prev!=NOMOVE) info->state.counterMoves[pos->pieces[TOSQ(prev)]][TOSQ(prev)]=move;
     }
    }
    if(pos->ply || (!info->restricted && info->options.MultiPV<=1)) StoreHashEntry(pos,move,beta,HFBETA,depth);
    return beta;
   }
   alpha=score;
  }
 }
 if(!legal) return inCheck ? -MATE+pos->ply : 0;
 if(pos->ply || (!info->restricted && info->options.MultiPV<=1)) StoreHashEntry(pos,bestMove,alpha,alpha>oldAlpha?HFEXACT:HFALPHA,depth);
 return alpha;
}
/* Helpers own all mutable position/search data. Only the coordinator performs
   protocol I/O, root tablebase selection, time allocation and final reporting. */
typedef struct {
 S_BOARD board;
 S_SEARCHINFO info;
 JaceThread *thread;
 JaceMutex *gate;
 JaceCondition *start;
 int *ready;
 int id;
} S_HELPER;
typedef struct {
 S_SEARCHCONTROL control;
 S_HELPER *helpers;
 JaceMutex *gate;
 JaceCondition *start;
 int ready,count;
} S_SEARCHPOOL;
static void HelperSearch(void *argument) {
 S_HELPER *worker=argument;S_SEARCHINFO *info=&worker->info;
 JaceMutexLock(worker->gate);
 while(!*worker->ready) JaceConditionWait(worker->start,worker->gate);
 JaceMutexUnlock(worker->gate);
 int previous=0;
 for(int depth=1+worker->id%2;depth<=info->depth && !info->stopped;depth++) {
  CheckUp(info);if(info->stopped) break;
  int alpha=-INFINITE,beta=INFINITE;
  if(depth>2 && abs(previous)<ISMATE) {alpha=previous-50;beta=previous+50;}
  int score=AlphaBeta(alpha,beta,depth,&worker->board,info,TRUE);
  if(!info->stopped && (score<=alpha || score>=beta) && (alpha!=-INFINITE || beta!=INFINITE))
   score=AlphaBeta(-INFINITE,INFINITE,depth,&worker->board,info,TRUE);
  if(info->stopped) break;
  previous=score;if(abs(score)>ISMATE) break;
 }
 PublishSearch(info);
}
static void ReleaseHelpers(S_SEARCHPOOL *pool) {
 JaceMutexLock(pool->gate);pool->ready=TRUE;
 JaceConditionBroadcast(pool->start);JaceMutexUnlock(pool->gate);
}
static void JoinHelpers(S_SEARCHPOOL *pool) {
 for(int i=0;i<pool->count;i++) {
  if(JaceThreadJoin(pool->helpers[i].thread)!=0) abort();
  FreeHashTable(pool->helpers[i].board.HashTable);
 }
}
static void FreePool(S_SEARCHPOOL *pool) {
 JaceConditionDestroy(pool->start);JaceMutexDestroy(pool->gate);
 free(pool->helpers);free(pool);
}
static S_SEARCHPOOL *StartHelpers(S_BOARD *pos,S_SEARCHINFO *info,int depth) {
 int wanted=info->options.Threads-1;
 if(wanted<1) return NULL;
 if(wanted>3) wanted=3;
 S_SEARCHPOOL *pool=calloc(1,sizeof *pool);
 if(!pool) goto failed;
 pool->helpers=calloc((size_t)wanted,sizeof *pool->helpers);
 pool->gate=JaceMutexCreate();pool->start=JaceConditionCreate();
 if(!pool->helpers || !pool->gate || !pool->start) {FreePool(pool);goto failed;}
 if(!EnableHashSharing(pos->HashTable)) {FreePool(pool);goto failed;}
 SearchControlInit(&pool->control,info->nodeLimit,info->timeset?info->stoptime:0);
 for(int i=0;i<wanted;i++) {
  S_HELPER *worker=&pool->helpers[i];CopyBoardForSearch(&worker->board,pos);
  worker->info=*info;worker->info.control=&pool->control;worker->info.helper=TRUE;
  worker->info.depth=depth;worker->info.timeset=FALSE;
  worker->id=i;worker->gate=pool->gate;worker->start=pool->start;worker->ready=&pool->ready;
  worker->thread=JaceThreadStart(HelperSearch,worker);
  if(!worker->thread) {
   FreeHashTable(worker->board.HashTable);SearchControlStop(&pool->control);
   ReleaseHelpers(pool);JoinHelpers(pool);FreePool(pool);DisableHashSharing(pos->HashTable);
   goto failed;
  }
  pool->count++;
 }
 info->control=&pool->control;
 ReleaseHelpers(pool);return pool;
failed:
 printf("info string SMP startup failed; using one search thread\n");return NULL;
}
static void FinishHelpers(S_SEARCHPOOL *pool,S_BOARD *pos,S_SEARCHINFO *info) {
 if(!pool) return;
 SearchControlStop(&pool->control);JoinHelpers(pool);PublishSearch(info);
 info->nodes=SearchControlNodes(&pool->control);info->tbHits=SearchControlTbHits(&pool->control);
 info->control=NULL;DisableHashSharing(pos->HashTable);FreePool(pool);
}

typedef struct {
 int score, count, seldepth;
 int pv[MAXDEPTH];
} S_ROOTLINE;

/* Restricted roots are not stored as full-position TT bounds. Build their PV
   explicitly from the selected root move, then follow legal child hash moves. */
static int RootPV(S_BOARD *pos,int first,int depth,int *pv) {
 int count=0,move=first,startPly=pos->ply;
 while(move!=NOMOVE && count<depth) {
  if(!MoveExists(pos,move) || !MakeMove(pos,move)) break;
  pv[count++]=move;
  if(PvDrawReached(pos)) break;
  move=ProbePvMove(pos);
 }
 while(pos->ply>startPly) TakeMove(pos);
 return count;
}
static void PrintInfo(S_BOARD *pos,S_SEARCHINFO *info,int depth,int score,
                      int rank,int count,const int *pv,int seldepth) {
 if(info->GAME_MODE==UCIMODE) {
  if(abs(score)>ISMATE) printf("info score mate %d ",score>0?(MATE-score+1)/2:-(MATE+score+1)/2);
  else printf("info score cp %d ",score);
  int64_t elapsed=GetTimeMs()-info->starttime;if(elapsed<0) elapsed=0;
  PublishSearch(info);
  uint64_t nodes=info->control?SearchControlNodes(info->control):info->nodes;
  uint64_t tbHits=info->control?SearchControlTbHits(info->control):info->tbHits;
  double nps=(double)nodes*1000.0/(double)(elapsed>0?elapsed:1);
  printf("depth %d seldepth %d nodes %" PRIu64 " nps %.0f hashfull %d time %" PRId64,
         depth,seldepth,nodes,nps,HashFull(pos->HashTable),elapsed);
  printf(" tbhits %" PRIu64,tbHits);
  if(rank) printf(" multipv %d",rank);
  printf(" pv");
 } else if(info->POST_THINKING) printf("%d %d %" PRId64 " %" PRIu64,depth,score,(GetTimeMs()-info->starttime)/10,info->nodes);
 if(info->GAME_MODE==UCIMODE || info->POST_THINKING) {
  for(int i=0;i<count;i++) {
   printf(" %s",PrMove(pv[i]));
  }
  printf("\n");
 }
}
/* Soft targets are checked only after a fully completed iteration. The hard
   deadline remains enforced by CheckUp, including during aspiration retries. */
static int SoftTimeReached(const S_SEARCHINFO *info,int depth,int stable,
                           int changed,int drop,int64_t now) {
 if(!info->adaptiveTime || !info->timeset || info->pondering || info->infinite ||
    info->GAME_MODE!=UCIMODE || depth<4) return FALSE;
 int percent=changed || drop>=35 ? 150 : stable>=3 ? 75 : 100;
 int64_t target=info->softBudget*percent/100;
 int64_t hard=info->stoptime-info->timeStart;
 if(target>hard) target=hard;
 if(target<1) target=1;
 return now-info->timeStart>=target;
}
void SearchPosition(S_BOARD *pos,S_SEARCHINFO *info) {
 ClearForSearch(pos,info);info->excludedCount=0;
 int bestMove=NOMOVE,bestScore=0,ponderMove=NOMOVE,stable=0;
 int multi=info->GAME_MODE==UCIMODE?info->options.MultiPV:1;
 if(multi<1) multi=1;
 if(multi>16) multi=16;
 S_MOVELIST list;GenerateAllMoves(pos,&list);
 int available=0;
 for(int i=0;i<list.count;i++) if(RootAllowed(info,list.moves[i].move) && MakeMove(pos,list.moves[i].move)) {
  TakeMove(pos);if(bestMove==NOMOVE) bestMove=list.moves[i].move;available++;
  if(multi==1) break; /* Preserve the normal single-PV search path. */
 }
 if(multi>available && available) multi=available;
 int tbRoot=FALSE;
 if(bestMove!=NOMOVE && info->GAME_MODE==UCIMODE && !PvDrawReached(pos)) {
  S_TBROOT roots;
  if(SyzygyRoot(pos,&roots,info->options.SyzygyProbeLimit)) {
   int count=0;
   for(int i=0;i<roots.count;i++)if(RootAllowed(info,roots.moves[i])) {
    roots.moves[count]=roots.moves[i];roots.scores[count]=roots.scores[i];roots.ranks[count++]=roots.ranks[i];
   }
   for(int i=1;i<count;i++)for(int j=i;j>0 && roots.ranks[j]>roots.ranks[j-1];j--) {
    int t=roots.moves[j];roots.moves[j]=roots.moves[j-1];roots.moves[j-1]=t;
    t=roots.scores[j];roots.scores[j]=roots.scores[j-1];roots.scores[j-1]=t;
    t=roots.ranks[j];roots.ranks[j]=roots.ranks[j-1];roots.ranks[j-1]=t;
   }
   if(count) {
    tbRoot=TRUE;info->tbHits++;bestMove=roots.moves[0];bestScore=roots.scores[0];
    for(int k=0;k<multi && k<count;k++)PrintInfo(pos,info,0,roots.scores[k],info->options.MultiPV>1?k+1:0,1,&roots.moves[k],0);
   }
  }
 }
 int book=!tbRoot && info->options.UseBook && bestMove!=NOMOVE && !info->restricted &&
          info->options.MultiPV<=1 && !info->pondering && !info->infinite ? GetBookMove(pos):NOMOVE;
 if(book!=NOMOVE && MoveExists(pos,book)) bestMove=book;else book=NOMOVE;
 int maxDepth=info->depth;
 if(maxDepth<1) maxDepth=1;
 if(maxDepth>=MAXDEPTH) maxDepth=MAXDEPTH-1;
 S_SEARCHPOOL *pool=NULL;
 if(!tbRoot && bestMove!=NOMOVE && book==NOMOVE && multi==1 && info->options.MultiPV==1 && info->GAME_MODE==UCIMODE)
  pool=StartHelpers(pos,info,maxDepth);
 if(!tbRoot && bestMove!=NOMOVE && book==NOMOVE) for(int depth=1;depth<=maxDepth;depth++) {
  info->seldepth=0;
  if(multi>1) {
   S_ROOTLINE lines[16];int completed=0;info->excludedCount=0;
   for(int k=0;k<multi;k++) {
    info->seldepth=0;info->state.rootBestMove=NOMOVE;
    int score=AlphaBeta(-INFINITE,INFINITE,depth,pos,info,TRUE);
    if(info->stopped || info->state.rootBestMove==NOMOVE) break;
    lines[k].score=score;lines[k].seldepth=info->seldepth;
    lines[k].count=RootPV(pos,info->state.rootBestMove,depth,lines[k].pv);
    info->excludedMoves[info->excludedCount++]=info->state.rootBestMove;completed++;
   }
   info->excludedCount=0;
   if(completed!=multi) break; /* Retain the previous complete result on stop. */
   for(int a=1;a<multi;a++) for(int b=a;b>0 && lines[b].score>lines[b-1].score;b--) {
    S_ROOTLINE tmp=lines[b];lines[b]=lines[b-1];lines[b-1]=tmp;
   }
   bestMove=lines[0].pv[0];bestScore=lines[0].score;
   ponderMove=lines[0].count>1?lines[0].pv[1]:NOMOVE;
   for(int k=0;k<multi;k++) PrintInfo(pos,info,depth,lines[k].score,k+1,lines[k].count,lines[k].pv,lines[k].seldepth);
   continue;
  }
  int previousMove=bestMove,previousScore=bestScore;
  int a=-INFINITE,b=INFINITE;
  if(depth>1 && abs(bestScore)<ISMATE) {a=bestScore-50;b=bestScore+50;}
  int score=AlphaBeta(a,b,depth,pos,info,TRUE);
  if(!info->stopped && (score<=a || score>=b) && (a!=-INFINITE || b!=INFINITE)) score=AlphaBeta(-INFINITE,INFINITE,depth,pos,info,TRUE);
  if(info->stopped) break;
  if(info->state.rootBestMove!=NOMOVE) bestMove=info->state.rootBestMove;
  bestScore=score;
  int pvCount=info->restricted?RootPV(pos,bestMove,depth,pos->PvArray):GetPvLine(depth,pos);
  if(pvCount==0 || pos->PvArray[0]!=bestMove) {pos->PvArray[0]=bestMove;pvCount=1;}
  ponderMove=pvCount>1?pos->PvArray[1]:NOMOVE;
  PrintInfo(pos,info,depth,score,info->options.MultiPV>1?1:0,pvCount,pos->PvArray,info->seldepth);
  if(abs(score)>ISMATE) break;
  int changed=bestMove!=previousMove,drop=previousScore-score;
  if(depth>1 && !changed && abs(score-previousScore)<=20) stable++;
  else stable=0;
  if(SoftTimeReached(info,depth,stable,changed,drop,GetTimeMs())) break;
 }
 FinishHelpers(pool,pos,info);
 if(info->GAME_MODE==UCIMODE) {
  WaitForSearchSignal(info);
  if(!info->quit) {
   printf("info nodes %" PRIu64 " tbhits %" PRIu64 "\n",info->nodes,info->tbHits);
   printf("bestmove %s",PrMove(bestMove));
   if(info->options.Ponder && ponderMove!=NOMOVE) printf(" ponder %s",PrMove(ponderMove));
   printf("\n");
  }
 } else if(bestMove!=NOMOVE) {
  printf("Jace plays %s\n",PrMove(bestMove));
  (void)MakeMove(pos,bestMove);pos->ply=0;
 }
}
