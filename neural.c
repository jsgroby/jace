#include "defs.h"
#include <string.h>
/* Rows 0..767 are piece-square features (A1=0), 768/769 are
 * Black/White to move, then the hidden bias and output weights.
 * Each board owns both perspectives. Only the immutable model is shared. */
static const int16_t weights[][16]={
#include "network.inc"
};
_Static_assert(sizeof weights == 24704, "Unexpected JACE network size");

void NeuralChange(S_BOARD *pos,int piece,int sq,int sign) {
 int id=(piece-1)*64+SQ64(sq);
 int mirror=((piece-1+6)%12)*64+(SQ64(sq)^56);
 pos->nnCount+=sign;
 for(int j=0;j<16;j++){
  pos->nn[0][j]+=sign*weights[id][j];
  pos->nn[1][j]+=sign*weights[mirror][j];
 }
}
void NeuralRefresh(S_BOARD *pos) {
 pos->nnCount=0;
 for(int j=0;j<16;j++) pos->nn[0][j]=pos->nn[1][j]=weights[770][j];
 for(int i=0;i<64;i++){
  int sq=SQ120(i);
  if(pos->pieces[sq]!=EMPTY) NeuralChange(pos,pos->pieces[sq],sq,1);
 }
}
int NeuralValid(const S_BOARD *pos) {
 /* Rebuild independently in debug checks without copying the board history. */
 int32_t expected[2][16];
 int count=0;
 for(int side=0;side<2;side++) {
  for(int j=0;j<16;j++) expected[side][j]=weights[770][j];
  for(int i=0;i<64;i++) {
   int piece=pos->pieces[SQ120(side ? (i^56) : i)];
   if(piece==EMPTY) continue;
   if(!side) count++;
   int row=((piece-1+6*side)%12)*64+i;
   for(int j=0;j<16;j++) expected[side][j]+=weights[row][j];
  }
 }
 return count==pos->nnCount && !memcmp(pos->nn,expected,sizeof expected);
}
int NeuralScore(const S_BOARD *pos) {
 if(pos->nnCount<=6) return 0;
 int sum=0;
 for(int side=0;side<2;side++){
  int turn=768+(pos->side==side);
  for(int j=0;j<16;j++){
   int h=pos->nn[side][j]+weights[turn][j];
   if(h<0) h=0;
   if(h>256) h=256;
   sum+=(side?-1:1)*weights[771][j]*h;
  }
 }
 /* Convert the perspective difference to White-relative centipawns.
  * Scale = 400 / (ln(10) * fitted K * 2 * 256 * 1024). */
 double cp=sum*0.0002588596890035213;
 return (int)(cp+(cp<0?-0.5:0.5));
}
