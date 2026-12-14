# JACE 2.0 evaluation

JACE adds a learned correction to its tuned tapered score. Each board holds
two 16-element sums, one for each color perspective. Moving a piece changes
only the affected piece-square rows. The side-to-move row is added at
evaluation, so null moves need no accumulator changes. The network is
read-only and workers keep their own board state. With six or fewer pieces,
or with TaperedEval disabled, the correction is zero.

## Training and provenance

The 250,000 training positions include 24,744 from local engine games and
225,256 from normal rated blitz and classical games in the [Lichess May
2013 archive](https://database.lichess.org/standard/lichess_db_standard_rated_2013-05.pgn.zst)
([CC0 database](https://database.lichess.org/)). The archive SHA-256 is
`f044607c9f565831524dbedfd474100c8604dba008600bfaf1b7a48ced74c17b`.
The training set covers 60,935 games. Sampling used up to eight positions
per game at least eight plies apart, excluding unstable positions.
Training, validation (16,000) and test (12,000) sets were separated by
game, opening family and color-normalized input. The fresh test is entirely
from human games. The local PGNs and complete training corpus are not bundled.

Each target averages the game result and White's expected score from Stockfish
19 WDL output. Searches started from FEN with a fresh 64 MB hash, one thread
and a budget of 250,000 nodes. Stockfish provided offline labels only.
No Stockfish network or executable is distributed with JACE.

The trainer minimized mean squared error using Adam (learning rate 0.003,
batch 128, seed 20261209). Validation selected epoch 26 of 30. The model
uses 768 piece-square inputs and two turn inputs. The shared hidden layer
clips activations to [0,1]. Half the difference between the two output
logits is converted to centipawns using K=1.28. Input and bias scale is
256 and output scale is 1024. The 12,352 signed 16-bit values in network.inc
have SHA-256 `fdcef5a2eab7406d445660c496bd727449a574c757a278e5b2e6429fd830e2d2`
when serialized in row order, little endian.

## Validation

On held-out outcomes the integer model had mean squared error 0.17324,
versus 0.17708 for the original calibrated classical score and 0.17418
for a linear correction. Those errors measure prediction quality.

Both paired matches used the same candidate and tuned baseline ad0a3c5,
60+1, one thread, 64 MB hash, no books, pondering or tablebase probing.
Each starting position was played with both colors.

| Match | Wins | Losses | Draws | Score |
|---|---:|---:|---:|---:|
| Initial | 149 | 45 | 62 | 70.31% |
| Fresh openings | 295 | 85 | 132 | 70.51% |

All game results were verified by legal replay. These matches measure the
change against the tuned baseline under these conditions. They do not
establish an absolute rating.
