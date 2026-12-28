#ifndef DEFS_H
#define DEFS_H

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>

// Comment out below line to turn off debugging
/* Define DEBUG only in diagnostic builds. */

#define MAX_HASH 1024

#ifndef DEBUG
#define ASSERT(n) ((void)sizeof(!!(n)))
#else
#define ASSERT(n) \
if(!(n)) { \
printf("%s - Failed",#n); \
printf("On %s ",__DATE__); \
printf("At %s ",__TIME__); \
printf("In File %s ",__FILE__); \
printf("At Line %d\n",__LINE__); \
exit(1);}
#endif

typedef unsigned long long U64;

#define ENGINE_VERSION "2.0"
#define ENGINE_AUTHOR "Jeffrey S. Groby"
#define NAME "Jace " ENGINE_VERSION
#define BRD_SQ_NUM 120

#define MAXGAMEMOVES 2048
#define MAXPOSITIONMOVES 256
#define MAXDEPTH 64

#define START_FEN  "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

#define INFINITE 30000
#define MATE (INFINITE - 128)
#define ISMATE (MATE - MAXDEPTH)

enum { EMPTY, wP, wN, wB, wR, wQ, wK, bP, bN, bB, bR, bQ, bK  };
enum { FILE_A, FILE_B, FILE_C, FILE_D, FILE_E, FILE_F, FILE_G, FILE_H, FILE_NONE };
enum { RANK_1, RANK_2, RANK_3, RANK_4, RANK_5, RANK_6, RANK_7, RANK_8, RANK_NONE };

enum { WHITE, BLACK, BOTH };
enum { UCIMODE, CONSOLEMODE };
enum {
  A1 = 21, B1, C1, D1, E1, F1, G1, H1,
  A2 = 31, B2, C2, D2, E2, F2, G2, H2,
  A3 = 41, B3, C3, D3, E3, F3, G3, H3,
  A4 = 51, B4, C4, D4, E4, F4, G4, H4,
  A5 = 61, B5, C5, D5, E5, F5, G5, H5,
  A6 = 71, B6, C6, D6, E6, F6, G6, H6,
  A7 = 81, B7, C7, D7, E7, F7, G7, H7,
  A8 = 91, B8, C8, D8, E8, F8, G8, H8, NO_SQ, OFFBOARD
};

enum { FALSE, TRUE };

enum { WKCA = 1, WQCA = 2, BKCA = 4, BQCA = 8 };

typedef struct {
	int move;
	int score;
 int see; /* INT_MAX until ordering evaluates this capture. */
} S_MOVE;

typedef struct {
	S_MOVE moves[MAXPOSITIONMOVES];
	int count;
} S_MOVELIST;

enum {  HFNONE, HFALPHA, HFBETA, HFEXACT};

typedef struct {
	U64 posKey;
	int move;
	int score;
	int depth;
	int flags;
	int fiftyMove;
	U64 context;
	unsigned generation;
} S_HASHENTRY;

typedef struct {
	S_HASHENTRY *pTable;
 struct S_HASHSYNC *sync; /* Optional shared stripes, immutable during dispatch. */
 int borrowed; /* A view may probe/store, but never resize, clear or free storage. */
	int numEntries;
	unsigned generation;
	uint64_t newWrite;
	uint64_t overWrite;
	uint64_t hit;
	uint64_t cut;
} S_HASHTABLE;

typedef struct {

	int move;
	int castlePerm;
	int enPas;
	int fiftyMove;
	U64 posKey;

} S_UNDO;

typedef struct {

	int pieces[BRD_SQ_NUM];
 int16_t nn[2][16];
 int nnCount;
 /* Search is bounded by MAXDEPTH. Longer game histories can evict
  * older entries, in which case TakeMove rebuilds from the board. */
 struct { int16_t value[2][16]; int count,historyIndex; } nnUndo[MAXDEPTH];
	U64 pawns[3];

	int KingSq[2];

	int side;
	int enPas;
	int fiftyMove;

	int ply;
	int hisPly;

	int castlePerm;

	U64 posKey;

	int pceNum[13];
	int bigPce[2];
	int majPce[2];
	int minPce[2];
	int material[2];

	S_UNDO history[MAXGAMEMOVES];

	// piece list
	int pList[13][10];

	S_HASHTABLE HashTable[1];
	int PvArray[MAXDEPTH];

	int searchHistory[13][BRD_SQ_NUM];
	int searchKillers[2][MAXDEPTH];

} S_BOARD;
void NeuralMove(S_BOARD *pos,int piece,int from,int to);
void CheckNeuralWeights(void);
void NeuralRefresh(S_BOARD *pos);
void NeuralChange(S_BOARD *pos,int piece,int sq,int sign);
int NeuralScore(const S_BOARD *pos);
int NeuralValid(const S_BOARD *pos);

typedef struct { int base,mg,eg; } S_PAWNSCORE;
typedef struct {
 U64 white,black;
 S_PAWNSCORE score;
 int valid;
} S_PAWNENTRY;
#define PAWN_CACHE_SIZE 4096u
typedef struct { S_PAWNENTRY entries[PAWN_CACHE_SIZE]; } S_PAWNCACHE;

typedef struct {
	int UseBook;
	int TaperedEval;
 int MultiPV, Ponder;
 int Threads;
 int MoveOverhead;
 int SyzygyProbeLimit;
} S_OPTIONS;

/* Mutable search-only state belongs to one search instance. */
typedef struct {
 int counterMoves[13][BRD_SQ_NUM];
 int rootBestMove;
 int singularDepth; /* Number of singular extensions on this path. */
 S_PAWNCACHE pawnCache;
} S_SEARCHSTATE;

typedef struct {

 S_SEARCHSTATE state;
 struct S_SEARCHCONTROL *control;
 int helper;
 uint64_t publishedNodes,publishedTb;
 S_OPTIONS options; /* Snapshot at search start; read-only during search. */
	int64_t starttime;
	int64_t stoptime;
	int depth;
	int seldepth;
	int timeset;
	int movestogo;
 int pondering, infinite;
 int64_t ponderBudget;
 uint64_t tbHits;
 int adaptiveTime;
 int64_t softBudget,timeStart;
 int restricted, searchMoveCount, searchMoves[MAXPOSITIONMOVES];
 int excludedCount, excludedMoves[MAXPOSITIONMOVES];

	uint64_t nodes;
	uint64_t nodeLimit;

	int quit;
	int stopped;

	uint64_t fh;
	uint64_t fhf;
	uint64_t nullCut;

	int GAME_MODE;
	int POST_THINKING;

} S_SEARCHINFO;




/* GAME MOVE */

/*
0000 0000 0000 0000 0000 0111 1111 -> From 0x7F
0000 0000 0000 0011 1111 1000 0000 -> To >> 7, 0x7F
0000 0000 0011 1100 0000 0000 0000 -> Captured >> 14, 0xF
0000 0000 0100 0000 0000 0000 0000 -> EP 0x40000
0000 0000 1000 0000 0000 0000 0000 -> Pawn Start 0x80000
0000 1111 0000 0000 0000 0000 0000 -> Promoted Piece >> 20, 0xF
0001 0000 0000 0000 0000 0000 0000 -> Castle 0x1000000
*/

#define FROMSQ(m) ((m) & 0x7F)
#define TOSQ(m) (((m)>>7) & 0x7F)
#define CAPTURED(m) (((m)>>14) & 0xF)
#define PROMOTED(m) (((m)>>20) & 0xF)

#define MFLAGEP 0x40000
#define MFLAGPS 0x80000
#define MFLAGCA 0x1000000

#define MFLAGCAP 0x7C000
#define MFLAGPROM 0xF00000

#define NOMOVE 0


/* MACROS */

#define FR2SQ(f,r) ( (21 + (f) ) + ( (r) * 10 ) )
#define SQ64(sq120) (Sq120ToSq64[(sq120)])
#define SQ120(sq64) (Sq64ToSq120[(sq64)])
#define POP(b) PopBit(b)
#define CNT(b) CountBits(b)
#define CLRBIT(bb,sq) ((bb) &= ClearMask[(sq)])
#define SETBIT(bb,sq) ((bb) |= SetMask[(sq)])

#define IsBQ(p) (PieceBishopQueen[(p)])
#define IsRQ(p) (PieceRookQueen[(p)])
#define IsKn(p) (PieceKnight[(p)])
#define IsKi(p) (PieceKing[(p)])

#define MIRROR64(sq) (Mirror64[(sq)])

/* GLOBALS */

extern int Sq120ToSq64[BRD_SQ_NUM];
extern int Sq64ToSq120[64];
extern U64 SetMask[64];
extern U64 ClearMask[64];
extern U64 PieceKeys[13][120];
extern U64 SideKey;
extern U64 CastleKeys[16];
extern char PceChar[];
extern char SideChar[];
extern char RankChar[];
extern char FileChar[];

extern int PieceBig[13];
extern int PieceMaj[13];
extern int PieceMin[13];
extern int PieceVal[13];
extern int PieceCol[13];
extern int PiecePawn[13];

extern const int KnDir[8];
extern const int RkDir[4];
extern const int BiDir[4];
extern const int KiDir[8];

extern int SEE(const S_BOARD *pos, int move);

extern int FilesBrd[BRD_SQ_NUM];
extern int RanksBrd[BRD_SQ_NUM];

extern int PieceKnight[13];
extern int PieceKing[13];
extern int PieceRookQueen[13];
extern int PieceBishopQueen[13];
extern int PieceSlides[13];

extern int Mirror64[64];

extern U64 FileBBMask[8];
extern U64 RankBBMask[8];

extern U64 BlackPassedMask[64];
extern U64 WhitePassedMask[64];
extern U64 IsolatedMask[64];

extern S_OPTIONS EngineOptions[1];

/* FUNCTIONS */

// init.c
extern void AllInit(void);

// bitboards.c
extern void PrintBitBoard(U64 bb);
extern int PopBit(U64 *bb);
extern int CountBits(U64 b);

// hashkeys.c
extern U64 RepetitionKey(const S_BOARD *pos);
extern U64 GeneratePosKey(const S_BOARD *pos);

// board.c
extern void ResetBoard(S_BOARD *pos);
extern int ParseFen(char *fen, S_BOARD *pos);
extern void PrintBoard(const S_BOARD *pos);
extern void UpdateListsMaterial(S_BOARD *pos);
extern int CheckBoard(const S_BOARD *pos);
extern void MirrorBoard(S_BOARD *pos);

// attack.c
extern int SqAttacked(const int sq, const int side, const S_BOARD *pos);

// io.c
extern char *PrMove(const int move);
extern char *PrSq(const int sq);
extern void PrintMoveList(const S_MOVELIST *list);
extern int ParseMove(char *ptrChar, S_BOARD *pos);


//validate.c
extern int SqOnBoard(const int sq);
extern int SideValid(const int side);
extern int FileRankValid(const int fr);
extern int PieceValidEmpty(const int pce);
extern int PieceValid(const int pce);
extern void MirrorEvalTest(S_BOARD *pos);
extern int SqIs120(const int sq);
extern int PceValidEmptyOffbrd(const int pce);
extern int MoveListOk(const S_MOVELIST *list,  const S_BOARD *pos);
extern void DebugAnalysisTest(S_BOARD *pos, S_SEARCHINFO *info);

// movegen.c
extern void GenerateAllMoves(const S_BOARD *pos, S_MOVELIST *list);
extern void GenerateAllCaps(const S_BOARD *pos, S_MOVELIST *list);
extern int MoveExists(S_BOARD *pos, const int move);
extern void InitMvvLva(void);

// makemove.c
extern int MakeMove(S_BOARD *pos, int move);
extern void TakeMove(S_BOARD *pos);
extern void MakeNullMove(S_BOARD *pos);
extern void TakeNullMove(S_BOARD *pos);

// perft.c
extern void PerftTest(int depth, S_BOARD *pos);

// search.c
extern void SearchPosition(S_BOARD *pos, S_SEARCHINFO *info);

// misc.c
extern int getNumberOfCores(void);
extern int64_t GetTimeMs(void);
extern int NextInputLine(char *line, size_t size);
extern int HasLegalMove(S_BOARD *pos);
extern int DeadMaterial(const S_BOARD *pos);
extern void ReadInput(S_SEARCHINFO *info);
extern void WaitForSearchSignal(S_SEARCHINFO *info);

// pvtable.c
extern void InitHashTable(S_HASHTABLE *table, const int MB);
extern void StoreHashEntry(S_BOARD *pos, const int move, int score, const int flags, const int depth);
extern int SingularBound(const S_BOARD *pos,int move,int depth,int *bound);
extern int ProbeHashEntry(S_BOARD *pos, int *move, int *score, int alpha, int beta, int depth);
extern int ProbePvMove(const S_BOARD *pos);
extern int PvDrawReached(const S_BOARD *pos);
extern int GetPvLine(const int depth, S_BOARD *pos);
extern void ClearHashTable(S_HASHTABLE *table);
extern void FreeHashTable(S_HASHTABLE *table);
extern int EnableHashSharing(S_HASHTABLE *table);
extern void DisableHashSharing(S_HASHTABLE *table);
extern S_HASHENTRY ReadHashEntry(const S_HASHTABLE *table,int index);
extern void CopyBoardForSearch(S_BOARD *dst, const S_BOARD *src);

// evaluate.c
extern int EvalPosition(const S_BOARD *pos);
extern int EvalPositionCached(const S_BOARD *pos, S_PAWNCACHE *cache);
extern int EvalPositionForSearch(const S_BOARD *pos, S_PAWNCACHE *cache, int tapered);
extern void MirrorEvalTest(S_BOARD *pos) ;

// uci.c
extern void Uci_Loop(S_BOARD *pos, S_SEARCHINFO *info);
extern int UciDebugCommand(const char *line);

// console.c
extern void Console_Loop(S_BOARD *pos, S_SEARCHINFO *info);

// polybook.c
extern int GetBookMove(S_BOARD *board);
extern void CleanPolyBook(void);
extern void InitPolyBook(void);


/* Optional Syzygy adapter; unavailable probes always fall back to search. */
typedef struct {int count,moves[MAXPOSITIONMOVES],scores[MAXPOSITIONMOVES],ranks[MAXPOSITIONMOVES];} S_TBROOT;
extern unsigned SyzygyInit(const char *path);
extern void SyzygyFree(void);
extern int SyzygyWdl(const S_BOARD *pos,int *score,int probeLimit);
extern int SyzygyRoot(S_BOARD *pos,S_TBROOT *out,int probeLimit);

#endif
