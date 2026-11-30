# History-aware late-move reductions experiment

Eligible quiet moves with history >=2048 receive one less ply of reduction. Existing eligibility, positive-history updates, depth floor and full-depth verification are unchanged. Read history before MakeMove. Zero history is not treated as failure. Constants fixed before testing.

This is distinct from the rejected broad PV-node LMR relaxation and history-penalty experiments. Production baseline is ad0a3c5; no rejected evaluation/root-ordering code is included.

Strict local full regression suite passed, including sanitizer, portable UCI, SMP, and real Syzygy tests. Added exclusion, monotonicity, depth-floor and history-boundary checks. Equal-time screen: 48 diagnostic plus 24 fresh opening groups, one second, one thread, 64MB, alternate order, available game history preserved. Candidate completed a shallower nominal depth in 21/72 and a deeper one in 2/72; this preserves more selective depth, so nominal depth is not a strength measure. It did not solve the three known cases at one second. Two held-out moves changed; reference estimates differed by +27/-8cp. Throughput was approximately 1% lower. Profile confirms the history rule activates. Results are neutral, not evidence of an Elo gain.

Next gate: 256 paired games against accepted main at 60+1, one thread, 64MB, fresh openings, books/tablebases disabled. Cross-platform CI and match results are required before considering promotion. No merging or release from this pilot alone.

The detailed local scripts and results are retained in investigations/history-lmr-20261130 of the project workspace. pilot.json records the screen summary; match manifest pins binaries and openings.
