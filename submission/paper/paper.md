!TITLE Framing the Innocent
!SUBTITLE A Budget-Resolved Benchmark of Sketch Poisoning in DDoS Detection
!KICKER Research work
!AUTHOR Abdikhamitov Adel
!AFFIL Professional Lyceum of Information Technologies No. 99 under the President of the Kyrgyz Republic
!EMAIL abdihamitov2008adel@gmail.com
!SUPERVISOR Scientific supervisor
!SUPNAME Rustamova Dinara Kosheevna
!SUPDEG Candidate of Physical and Mathematical Sciences, Associate Professor
!SUPWORK Kyrgyz National University named after J. Balasagyn
!SUPEMAIL drustamova80@gmail.com
!DATE December 2026
!PAGEBREAK
!ABSTRACT
Sketch data structures such as the Count-Min Sketch are a standard building block of high-speed DDoS detection, where per-source counters must fit in a few megabytes of fast memory. Their accuracy guarantees assume that the stream is independent of the hash functions. In a DDoS setting this assumption fails: the attacker chooses the source addresses, and with IP spoofing those addresses are arbitrary. We study the resulting injection channel, in which the adversary sends packets with chosen spoofed keys but never queries the sketch. We formalize the channel, prove that insertion-only Count-Min and conservative-update sketches can never underestimate a key, and derive the packet cost of raising an innocent key above a detection threshold. The analysis predicts a sharp gap between targeted aliasing and uniform spraying, and it identifies top-k reporting as a second, ranking-based attack surface. We build a reproducible C++20 benchmark with nine defenses, four attack families, nine injection budgets, and sixteen seeds on a two-million-packet Zipf workload. Targeted framing succeeds with a budget of 1.6 percent of the window, while spraying has no effect at 10 percent. Per-window keyed hashing and exact verification eliminate collision framing, conservative update blocks stealth aliasing, and quadrupling memory only moves the critical budget to 3.3 percent. A targeted fingerprint search against HeavyKeeper frames a victim at 0.5 percent, and spoofing the victim's own address defeats every sketch at the same budget, including exact counting. We release the code, raw results, and figures.
!KEYWORDS DDoS detection; Count-Min Sketch; heavy hitters; algorithmic poisoning; reproducible benchmark; source address validation
## 1. Introduction

A DDoS mitigation pipeline begins with a simple measurement: count packets per source address over a short window and report the addresses that exceed a threshold or occupy the top of the ranking. At line rate this measurement cannot keep an exact counter for every IPv4 address. Operators use sketches, and the Count-Min Sketch (CMS) is the most common choice. A CMS with four rows and 65,536 counters per row needs one megabyte and answers a frequency query with a one-sided error of about 0.005 percent of the window, with high probability [2], [6], [29].

The guarantee is stated for a stream that is independent of the hash functions. In a DDoS attack the stream is not independent. The attacker selects the source addresses, and with source-address spoofing those addresses are arbitrary [16], [18], [30]. If the hash functions are fixed and known, the attacker can choose keys that land in the counters of an innocent host. No query interface is required. The attacker sends packets, and the sketch does the rest.

Two research lines touch this problem but do not meet. One studies adaptive adversaries that query the sketch and learn its randomness. Markelon, Filic, and Shrimpton show that CMS and HeavyKeeper can be driven to large estimation errors by adaptive updates [19]. Ristache and Onak sharpen the conditions under which CMS is safe, including universal hashing and query bounds [20]. Cohen, Nelson, Sarlos, and Stemmer give a lower bound for CountSketch under adaptive inputs [23]. This line is theoretically strong, but a packet-level attacker usually has no query interface. The other line studies pollution in specific designs. The Siamese Counter paper introduces a pollution attack against sketches with small counters and proposes a defense [24]. What is missing is a budget-resolved, end-to-end measurement of standard CMS and conservative update under injection, with detection metrics and explicit defense costs.

This paper closes that gap. We make five contributions.

- We separate the injection channel from the adaptive-query channel and formalize a threat model that matches source-address spoofing: the attacker controls keys and packet volume, knows the algorithm and its hash family, and has no query access.
- We prove a monotonicity lemma: insertion-only CMS and conservative update (CU) never underestimate a key. The lemma has a practical corollary. The attacker can only inflate an innocent key above the threshold (framing) or displace true heavy hitters from a top-k list (eviction). Recall against true heavy hitters stays at one under any injection.
- We derive the packet cost of framing. For a key with current estimate f(v) and threshold T, CMS needs d(T - f(v)) packets, independent of the sketch width, and the precomputation costs O(dw) hash evaluations. Uniform spraying needs about Tw/N packets, which is 65 times the window in our configuration, so it is not a practical attack against a threshold rule.
- We build a reproducible C++20 benchmark with nine defenses, four attack families, nine injection budgets, and sixteen seeds. The artifact emits raw CSV, the analysis scripts rebuild every table and figure, and the aliasing precomputation is measured rather than assumed.
- We measure the defenses. A targeted loud attack frames all five protected keys at 1.6 percent of the window. A stealth attack with distinct aliases achieves the same detection effect while keeping the largest alias estimate at 3.5 percent of the threshold. Per-window keyed hashing and exact verification remove collision framing. Conservative update removes stealth framing but not loud framing. Quadrupling the memory moves the critical budget to 3.3 percent. HeavyKeeper resists random bucket collisions, yet a fingerprint-aware search frames a victim at 0.5 percent. Spoofing the victim's own address defeats every sketch at 0.5 percent, including exact counting, which shows that the last case is a network-layer problem rather than a sketching problem.

The rest of the paper is organized as follows. Section 2 reviews sketches, DDoS detection, and the two attack models. Section 3 defines the threat model and the attack and defense families. Section 4 gives the analysis and the pre-registered hypotheses. Section 5 describes the benchmark. Section 6 reports the results. Section 7 discusses what a defender should deploy, Section 8 lists limitations and dual-use concerns, and Section 9 concludes. The artifact and reproduction commands are in Appendix A.

## 2. Background and Related Work

### 2.1 Sketches in DDoS detection

A sketch summarizes a stream in sublinear space. The CMS uses a matrix of d rows and w counters. Each row has a hash function h~i~. An update of key x increments C[i, h~i~(x)] in every row. A query returns the minimum of the d counters [2]. With w = ⌈e / ε⌉ and d = ⌈ln(1 / δ)⌉, the estimate F(x) satisfies

!EQ F(x) ≤ f(x) + ε × N

with probability at least 1 - δ, where N is the number of updates and f(x) is the true frequency [2], [6]. The error is one-sided: F(x) is never below f(x) in the insertion-only model. That asymmetry is the starting point of our analysis.

Conservative update changes the update rule. On a packet from x, the sketch finds the minimum counter among the d buckets of x and increments only the counters equal to that minimum [3]. The estimate is still the minimum. CU reduces overestimation from collisions and is popular in network measurement because it is cheap and improves accuracy on skewed traffic.

CountSketch takes a different route. Each row stores signed counters, and an update adds +1 or -1 according to a sign hash [4]. The estimate is the median of the d signed counters after multiplying each by its sign. The median makes the estimator robust to a small number of corrupted rows, but the counters are not monotone: collisions can move an estimate down as well as up.

HeavyKeeper targets top-k elephant flows [5]. Each bucket stores a fingerprint and a counter. On a collision with a different fingerprint, the stored counter is decremented with probability b^(-count), where b is a decay factor slightly above one. A query returns the maximum count among the rows whose fingerprint matches. The exponential decay removes small flows and keeps large ones, which gives HeavyKeeper high precision at small memory. The price is that the estimator is not monotone and that the fingerprint is only eight bits in the common implementation.

Two deployment techniques matter for our defenses. Keyed hashing reseeds the hash functions every window. An attacker who does not know the current seed cannot predict which counters a key will touch. Exact verification sends the candidates reported by the sketch to a second stage that counts them exactly, for example with a small hash table or a Space-Saving summary [7], [8]. Both techniques are cheap relative to the sketch itself, and both appear in operational systems in some form.

DDoS detection uses sketches in two reporting modes. A threshold rule flags every key with F(x) ≥ T, where T = φ × N. A top-k rule sorts the estimates and reports the first k keys. The threshold rule controls false positives directly. The top-k rule is common in dashboards and mitigation lists because it always returns a fixed number of candidates. The two rules have different attack surfaces, and this difference is one of our results.

### 2.2 Two axes of sketch attacks

The literature conflates two adversarial models. Table 1 separates them.

!TABLE axis|Table 1. Two attack axes for compact frequency estimators.

On axis A, the adversary can query the sketch and observe estimates. It uses the answers to learn hash collisions or to steer the internal randomness, then sends adaptive updates. The model is powerful and matches applications such as analytics APIs or learned indexes, where the adversary can probe the structure. Markelon et al. use it to break CMS and HeavyKeeper [19]. Ristache and Onak characterize when CMS remains safe under adaptive queries [20]. Cohen et al. prove a lower bound for CountSketch [23]. Ben-Eliezer et al. provide a general framework for adversarially robust streaming [21]. Clayton, Patton, and Shrimpton give a formal security treatment of probabilistic data structures [22].

On axis B, the adversary cannot query the sketch. It only controls the stream. In a network this is the natural model: the attacker sends packets with spoofed source addresses. The sketch sees exactly the stream the attacker chooses, but the attacker learns the result only from the defender's actions, if at all. The Siamese Counter work is the closest to this axis, but it focuses on sketches with small counters and extensions, not on standard CMS or CU [24]. The original CMS paper and its follow-ups analyze oblivious streams [2], [3], [6]. Network measurement papers evaluate accuracy on realistic traffic but not adversarial key selection [9], [10], [11], [12].

The distinction matters for defenses. Keyed hashing is not a complete defense on axis A: an adaptive attacker can query the new seed after a reseed. It is a strong defense on axis B, because the attacker must commit to packets before seeing the seed. Our benchmark therefore isolates axis B and treats axis A as a separate, stronger model.

### 2.3 Gap

Three gaps follow from Table 1. First, there is no budget-resolved measurement of standard CMS and CU under injection. Existing work either proves bounds for adaptive queries or evaluates a specialized structure. Second, the cost of framing is usually stated asymptotically, without the constants that decide whether an attack fits inside a DDoS budget. Third, defenses are compared on accuracy in isolation, not on the triple of detection quality, memory, and throughput that an operator actually pays.

This paper fills the three gaps with a controlled benchmark. The workload is synthetic, which is a limitation, but it gives exact ground truth and lets us vary one factor at a time. The next section defines the threat model precisely.

## 3. Threat Model

### 3.1 Attacker capabilities

We consider a defender that observes one window of N packets and builds a sketch over a key that identifies a source, for example the source IPv4 address. The defender reports keys with F(x) ≥ T or the top-k keys by F(x).

The attacker has four capabilities.

- It can send B packets in the window, where B = ρ × N and ρ is the injection budget. The budget is the main independent variable of the study.
- It can choose the source key of each packet from a spoofable set S. We assume partial source address validation: the victim is outside S, so the attacker cannot use the victim's address in attacks A0 to A2. Addresses inside S are free.
- It knows the algorithm, its parameters, and the hash family. In the white-box setting it also knows the hash seeds. This is the worst case for the defender and the right model for fixed public hash functions.
- It can precompute offline. We measure both the packet budget and the precomputation cost, because a cheap packet attack with an expensive search is not necessarily practical.

The attacker cannot query the sketch in the main model. It also cannot observe the defender's internal counters. It may know the detection rule and the threshold, which we assume it does.

Attack A3 relaxes the spoofable-set assumption: the attacker can use the victim's own address. This is the source-spoofing case that ingress filtering is designed to stop [16], [17]. We include it as an impossibility baseline, not as a sketch attack.

### 3.2 Attack families

We study four attacks. Figure 1 previews their effect on CMS.

A0, uniform spray. The attacker sends B packets to uniformly random keys in S. This is the naive pollution attack. It adds a small Poisson load to every bucket but does not target a key.

A1, loud framing. For each victim v, the attacker selects one alias key per row that collides with v in that row, and sends B / (m d) packets to each alias, where m is the number of victims and d is the number of rows. Every alias becomes a heavy flow in its own right. The victim's estimate rises because all d of its counters are hit. The attack is effective but visible: the aliases appear in any top-k list.

A2, stealth framing. For each victim and row, the attacker selects many distinct aliases and sends one packet to each, cycling through the list if the budget exceeds the number of aliases. No single alias becomes heavy, but the victim's counters still rise. The same traffic also injects ghost keys into a top-k list if the victim is a quiet address: the victim appears heavy to the sketch while its true packet count is zero.

A3, source spoofing. The attacker sends B / m packets with the victim's own source address. The victim's true count rises, so every estimator, including exact counting, sees a heavy key. No sketch-level defense can separate this traffic from legitimate traffic from the victim.

The attacks are static: all aliases are computed before the window. An adaptive variant that queries the sketch is out of scope and is discussed in Section 8.

### 3.3 Defenses

We evaluate nine defenses. D0 is CMS with d = 4 and w = 65,536. D1 is CMS with conservative update and the same memory. D2 is CountSketch with d = 5 and w = 65,536. D3 is HeavyKeeper with d = 4, w = 65,536, and decay b = 1.08. D4 is CMS with a fresh secret seed per window. D5 is CMS followed by exact verification of the candidates. D6 is CU followed by exact verification. D7 is CMS with twice the width and twice the depth, which uses four times the memory. D8 is exact counting with a hash table, which is the accuracy upper bound and the memory lower bound.

The defenses are not equal in cost. D4 changes one seed per window and adds no memory. D5 and D6 add a candidate table and a second pass over the window, which we account for in memory and time. D7 buys robustness with memory. D8 is not deployable at line rate for a full IPv4 universe, but it shows what the sketch loses.

Table 2 lists the parameters. The threshold is T = 2,000 packets, which is 0.1 percent of a two-million-packet window. The top-k rule uses k = 50. The workload has 69 true heavy hitters on average, so the top-50 list is a proper subset of the heavy hitters and eviction is measurable.

!TABLE params|Table 2. Benchmark parameters.

### 3.4 Scope and assumptions

The model omits several factors that matter in production. We do not model botnet size, packet timing, or the cost of maintaining many windows. We assume that the attacker can send any key in S, which is optimistic for the attacker when SAV is widely deployed and pessimistic when it is not. We assume that the hash functions are known, which is the worst case; a secret hash family reduces the attack to spraying, as our keyed defense shows. We assume a single threshold and a single k. Section 8 discusses how the results scale.

The model also assumes that the defender queries the protected keys. A framing attack against a specific host only matters if the detector evaluates that host. In a DDoS mitigation system the protected hosts are known, so this is realistic. Our benchmark includes five protected keys in the candidate set even if they never appear in the stream, which matches a protected-asset list.

## 4. Analysis

### 4.1 Notation

Let S be a window of N updates. For a key x, f(x) is the true number of updates. A sketch returns F(x). The threshold is T = φ × N. For CMS, C[i, j] is the counter in row i and bucket j, and h~i~(x) is the bucket of x in row i. The estimate is

!EQ F(x) = min~i = 1..d~ C[i, h~i~(x)].

The depth is d, the width is w, and the load factor of a row is N / w. For a victim v, the gap to the threshold is Δ = max(0, T - f(v)).

### 4.2 Lemma 1: no underestimation in insertion-only CMS and CU

Lemma 1. For CMS with nonnegative counters and unit insertions, F(x) ≥ f(x) for every key x. The same holds for conservative update.

Proof for CMS. Every update of x increments all d counters C[i, h~i~(x)] by one. No operation decrements a counter. After f(x) updates of x, each of the d counters is at least f(x), so their minimum is at least f(x).

Proof for CU. Let M(t) be the minimum of the d counters of x after t updates of x. On an update of x, every counter equal to the minimum is incremented, so M increases by exactly one. Counters can only increase between updates of x, so M never decreases. Starting from zero, after f(x) updates of x, M ≥ f(x). Since F(x) = M at the end of the window, F(x) ≥ f(x).

The lemma is simple, but it organizes the attack space. A packet from a key other than v can only add to the counters of v, never subtract. An attacker therefore cannot make a true heavy hitter look light in CMS or CU. It can only make an innocent key look heavy, or make a true heavy hitter look less important relative to other keys in a ranking.

### 4.3 Corollary: two channels

Corollary 1. Under insertion-only CMS or CU, an injection attack has exactly two useful channels.

- Framing: raise F(v) above T for a key v with f(v) < T. The detector reports a false positive and may block an innocent host.
- Displacement: raise decoy or ghost keys above true heavy hitters in a top-k ranking. The detector still sees the true heavy hitters in its counters, but it does not report them because the list is full.

The corollary has a sharp consequence for the threshold rule. Recall against true heavy hitters is one under any injection, because no true heavy hitter can fall below T. The attack can only reduce precision and increase the number of flagged keys. For the top-k rule, recall is not protected: a true heavy hitter can be pushed out of the first k positions even though its estimate is still correct.

This is why we report framing success rate and top-k eviction separately. A defense that only measures recall will miss the entire top-k channel.

### 4.4 Proposition 1: the packet cost of framing

Proposition 1. Consider CMS with d rows and w buckets per row, and a victim v with f(v) < T. Under universal hashing [25], an attacker that uses keys different from v needs at least Δ packets to raise F(v) to T, because one packet contributes at most d increments and each of the d counters must rise by Δ. The c = 1 strategy achieves d × Δ packets with O(d w) precomputation. A key that collides in c rows reduces the packet count to d × Δ / c but costs about w^(c-1) trials to find.

Argument. To raise the minimum of the d counters to T, every one of the d counters of v must increase by Δ. A packet from a key x increments the counter of v in row i only if h~i~(x) = h~i~(v). The number of rows in which x collides with v is a random variable c(x). A packet contributes c(x) increments in total. If the attacker finds a key with c = 1 for each row, it can raise one counter at a time and needs exactly Δ packets per row, or d × Δ packets in total. Finding such a key costs about w trials per row, because the bucket of v is one of w buckets. A key with c ≥ 2 saves packets, since one packet then increments two or more counters, but the search costs about w^(c-1) trials. For c = 2 the packet saving is a factor of two and the search cost grows by a factor of w, which is 65,536 in our setting. The c = 1 strategy is therefore the practical optimum.

The proposition ignores collisions from background traffic, which only help the attacker by adding positive noise. It also assumes that the attacker can query the hash function, which is true in the white-box model. The measured costs in Section 6 match the prediction: CMS needs 8,000 packets per victim for T = 2,000 and d = 4, or 0.4 percent of a two-million-packet window. Five victims need 40,000 packets, or 2 percent.

### 4.5 Proposition 2: spray is not a framing attack

Proposition 2. Suppose the attacker sends B = ρ × N packets to uniformly random keys. In one row, the load of a fixed bucket is Poisson with mean λ = ρ × N / w. To reach the threshold T with constant probability, the attacker needs ρ ≈ T w / N. For T = 2,000, w = 65,536, and N = 2,000,000, this is ρ = 65.5, or 6,550 percent of the window.

The Chernoff bound [27] makes the gap sharper. For any λ < T,

!EQ Pr[Poisson(λ) ≥ T] ≤ (e × λ / T)^T.

At ρ = 0.10, λ = 3.05 and T = 2,000. The bound is (0.00415)^2000, which is astronomically small. A spray can add a few packets of noise to every key, but it cannot lift a key from zero to the threshold. The same conclusion holds for CU, where the minimum of d rows is even harder to move with uniform traffic.

Proposition 2 explains the standard intuition that random pollution is weak. The interesting question is how weak it is relative to a targeted attack. The answer is a factor of about 3,300 in packet budget at T = 2,000, and the factor grows linearly with T and w.

### 4.6 Non-monotone estimators

CountSketch and HeavyKeeper do not satisfy Lemma 1, and their attack surfaces differ.

CountSketch. An update adds +1 or -1 to each row according to a sign hash. A collision with a negative sign can reduce a counter. To frame a victim, the attacker needs the median of d signed counters to exceed T. With d = 5, three aligned rows are enough, so the packet cost is 3 × Δ instead of 4 × Δ. The saving is 25 percent, but the variance of CountSketch is much higher on heavy-tailed traffic: the bucket noise is proportional to the second moment of the frequency vector divided by w, not to N / w. In our workload the bucket noise is on the order of several hundred packets, which offsets the cheaper framing and makes the estimator noisier at the threshold. CountSketch can also underestimate a true heavy hitter through negative collisions, which CMS cannot do.

HeavyKeeper. A bucket collision with a different fingerprint does not increment the counter; it decrements it with probability b^(-count). For a large count the probability is effectively zero, so random collisions cannot inflate a victim. This is why HeavyKeeper is robust to A0, A1, and A2 in our measurements. The fingerprint is the weak point. It is eight bits, so a bucket collision with a matching fingerprint occurs with probability 1 / 256 per trial. An attacker who can evaluate the fingerprint can find a bucket-and-fingerprint collision in about 256 × w trials. Because the estimate is the maximum over matching rows, one such alias in one row is enough to raise the victim's estimate. The packet cost is Δ, not d × Δ. Section 6.4 measures this channel: 71 million hash evaluations and 10,000 packets, or 0.5 percent of the window, frame 67.5 percent of the protected keys.

The contrast is the main qualitative result for H5. Monotonicity protects CMS from underestimation but makes every row a target. Non-monotonicity protects HeavyKeeper from random collisions but opens a cheaper fingerprint channel. Neither property is uniformly better.

### 4.7 Pre-registered hypotheses

Table 3 lists the hypotheses and the predicted effects. We fixed them before running the full grid.

!TABLE hypotheses|Table 3. Pre-registered hypotheses and predictions.

## 5. Benchmark Design

### 5.1 Workload

The workload is a Zipf stream with exponent α = 1.0 over one million keys. Each window has two million packets. We chose Zipf because network flow sizes and source frequencies are heavy-tailed, and because the exponent controls how many keys are near the threshold [13]. The stream is generated once per seed, and the attack traffic is appended as a burst at the end of the window. The burst models a DDoS injection episode. For CMS and CU the order does not matter; for HeavyKeeper the burst is the most favorable placement for the attacker, because decay has no time to act after the burst. The reported HeavyKeeper numbers are therefore conservative for the defense.

The exact ground truth is an unordered map from key to count. The true heavy hitters are the keys with f(x) ≥ T. With the parameters above there are 69 true heavy hitters on average. The 50th largest benign key has about 2,842 packets, so the top-50 list has real competition and eviction is not trivial.

We use sixteen seeds. Each seed changes the Zipf sample, the random probes, and the keyed hash seed. The aliases are computed for a fixed public seed, which is the white-box worst case.

### 5.2 Attacks

The attacker has a precomputed alias table for five protected keys. Three keys are quiet (base count near zero) and two are borderline (base count near 1,000, about half the threshold). The split lets us separate framing a host that is nowhere near the threshold from framing a host that is already close.

A0 spray uses uniform keys in the spoofable range. A1 loud framing uses one alias per row and sends B / (m d) packets to each alias, where m = 5 and d is the number of rows used by the defense. A2 stealth framing uses up to 2,000 distinct aliases per row and cycles through them, so each alias receives about B / (m d 2,000) packets. A3 source spoofing sends B / m packets with each victim's own address.

The number of rows depends on the defense, because the attacker is white-box and targets the minimal set that works. CMS, CU, keyed hashing, verification, and HeavyKeeper use four rows. CountSketch uses three rows, since three of five aligned rows determine the median. The 8x-memory CMS uses eight rows and a width of 131,072, and the attacker uses a separate alias table computed for that width. This is the fair comparison: a defender who doubles the width and depth forces the attacker to redo the search at four times the precomputation cost, but the packet cost still scales with the number of rows.

Alias construction scans keys in increasing order and keeps those that collide with the target bucket and have the right sign. For CountSketch the sign of the alias must match the sign of the victim in that row, otherwise the update moves the estimate in the wrong direction. The main table has 80,000 aliases (five victims, eight rows, 2,000 per cell). Building it took 10.5 billion hash evaluations, about 15 to 60 seconds on one core depending on cache state. The wide table for the 8x defense has the same size and took 21 billion evaluations, about 105 seconds. These are one-time costs. The attacker can reuse the table across windows until the defender reseeds.

### 5.3 Defenses

D0 CMS uses d = 4 and w = 65,536, which is one megabyte of counters. D1 CU uses the same memory. D2 CountSketch uses d = 5, which is 1.25 megabytes. D3 HeavyKeeper uses d = 4 and 32-bit counters with an 8-bit fingerprint, which is two megabytes. D4 keyed CMS uses a fresh 64-bit seed per window. D5 and D6 add a verifier that counts the candidates exactly. The verifier is modeled as a hash table with 4,096 slots and 32 bytes per slot, plus a second pass over the window. D7 uses d = 8 and w = 131,072, which is four megabytes. D8 is an exact hash table, which uses about 13.7 megabytes for this window.

The tracker that extracts candidates is shared by all sketch defenses. It maintains a min-heap of 4,096 keys and a small open-addressing map. Its memory is about 0.3 megabytes and is included in the reported totals where relevant. The tracker is necessary for a top-k rule, and it is also the reason the full-pipeline throughput is lower than the raw update rate.

### 5.4 Metrics

Framing success rate (FSR) is the fraction of the five protected keys with F(v) ≥ T. It is averaged over seeds and reported with a 95 percent bootstrap confidence interval.

Critical budget (ρ*) is the smallest injection budget at which FSR reaches 0.5. We interpolate linearly between the two grid points that bracket 0.5 and average over seeds. If an attack never reaches 0.5 within the grid, we censor it at 10 percent and mark it in the figures.

Precision, recall, and F1 use the flagged set and the true heavy hitter set. A flagged key is a true positive if its true count is at least T. This definition counts attacker aliases that are genuinely heavy as true positives, which is correct for a detector: a spoofed alias that sends 5,000 packets is a heavy source, and blocking it is reasonable.

Top-k eviction is the fraction of the 50 benign keys with the highest true counts that are missing from the reported top-50. Benign means that the key was not injected by the attacker. A ghost key with true count zero that enters the top-50 therefore increases eviction without being a true positive.

Alias visibility is the largest estimate among the injected alias keys. It measures whether the attack is visible to the defender. A loud attack has visibility near T; a stealth attack should stay far below T.

False positive rate on probes is the fraction of 20,000 random non-heavy keys that are flagged. It measures collateral damage from spray and collisions. Mean overestimation is the average of F(x) - f(x) over the same probes.

Memory is the sum of the sketch, the tracker, and the verifier. Throughput is measured on one core with a two-million-update stream, median of five runs, and reported as millions of packets per second for the update path. The absolute numbers depend on the machine and are indicative; the relative order is stable.

### 5.5 Statistics and reproducibility

All experiments use sixteen seeds. We report 95 percent bootstrap confidence intervals with 4,000 resamples. For paired comparisons between defenses at a fixed attack and budget, we bootstrap the per-seed differences and report the fraction of resamples with a non-positive difference as a one-sided p-value, with Holm correction across the six comparisons in Table 7. The intervals are exact for outcomes that are identical across seeds, such as FSR 0 or 1 at a fixed budget, and wider near a transition. This is why we also report the full curves.

The artifact is a C++20 repository with no external dependencies beyond the standard library. The commands are in Appendix A. The raw CSV has one row per seed, attack, budget, and defense. The analysis script rebuilds the summary tables, the critical budgets, and the figures. The alias precomputation is a separate command with its own timing output, so the precomputation cost can be audited independently of the packet cost.

## 6. Results

### 6.1 Baseline accuracy and cost

Table 4 reports the clean-window behavior at ρ = 0. CMS, CU, CountSketch, keyed hashing, verification, and the 8x defense all recover the true heavy hitters with recall 1.0. The top-50 recall is 0.724 for every defense except HeavyKeeper, because the window has 69 true heavy hitters and the list has 50 slots. That ceiling is a property of k, not of the sketch.

Precision separates the estimators. CMS has 0.996 because a few collision false positives cross the threshold. CU reaches 1.000. CountSketch reaches 0.999. HeavyKeeper reaches 0.941: its eight-bit fingerprints produce about four extra flags per window, and its top-50 recall drops to 0.688 because decay and fingerprint collisions move borderline keys. This is the accuracy cost of non-monotone estimation, and it is visible before any attacker appears.

The memory column includes the sketch, the candidate tracker, and the verifier. CMS and CU need 1.38 megabytes, CountSketch 1.64, HeavyKeeper 2.42, the verifier 1.57, the 8x defense 4.52, and exact counting 13.7. The update throughput is measured without the tracker: CMS reaches 84 million packets per second, CU 29, CountSketch 10, HeavyKeeper 14, and the 8x defense 26. The tracker reduces the full pipeline to roughly 8 to 24 million packets per second, depending on the defense. These numbers are indicative of one machine, but the ordering is stable: CU pays for its minimum search, CountSketch pays for sorting five counters, and the 8x defense pays for four times the memory.

!TABLE baseline|Table 4. Clean-window accuracy, memory, and update throughput. Memory includes the sketch, tracker, and verifier. Throughput is the update path only, median of five runs on one core.

### 6.2 H1: targeted aliasing versus spraying

Figure 1 shows the framing success rate for CMS under the four attacks. A0 spray is flat at zero across the entire grid, including 10 percent of the window. A1 and A2 rise together and reach 1.0 at 2 percent. A3 rises earlier and reaches 1.0 at 0.5 percent.

The critical budgets are in Table 5. CMS framing has ρ* = 1.58 percent for both A1 and A2. The 95 percent bootstrap interval is degenerate at 1.58 percent: every seed crosses 0.5 between the same two grid points, because the attack cost is deterministic in the packet count. Spray never reaches 0.5 within the grid, so its critical budget is censored at 10 percent. The measured lower bound on the gap is therefore 6.3 times. The ratio is much larger: Proposition 2 says a spray needs 6,550 percent of the window to move one bucket to T, which is about 4,100 times the targeted budget for five victims.

The experiment supports the qualitative form of H1. The specific prediction in Table 3, FSR at least 0.9 at a 1 percent budget, was not met: at 1 percent the per-victim budget is 1,000 packets, which is enough for only one of the two borderline keys. The attack reaches 1.0 at 2 percent. The gap prediction holds with a wide margin. Uniform pollution is not a framing attack at any budget a botnet can supply. The reason is visible in the probe statistics: at 10 percent spray, the mean overestimation of a random key is 7.6 packets and the false positive rate is zero. Spray adds noise, not flags.

!FIG figures_framing/fig1_framing.png|6.4|Figure 1. Framing success rate against CMS as a function of the injection budget. A0 spray has no effect. A1 loud and A2 stealth framing coincide at the threshold and reach 1.0 at 2 percent. A3 source spoofing reaches 1.0 at 0.5 percent. Shaded bands are 95 percent bootstrap intervals over 16 seeds.

!TABLE attacks|Table 5. Critical budget and visibility by attack under CMS. Visibility is the largest estimate among injected keys at a 2 percent budget. A3 has no injected alias because the victim's own address is used.

### 6.3 H2 to H4: which defenses actually help

Figure 2 and Table 6 compare the defenses under A2. The picture is more interesting than a single ranking.

Conservative update. CU raises the loud critical budget from 1.58 to 1.75 percent, an 11 percent increase, and it blocks stealth framing completely: A2 never reaches 0.5 within 10 percent. The mechanism follows from the update rule. In A2 each alias receives a handful of packets. Its other-row counters are around the background load of 30 packets, far below the victim's bucket, which is being pushed toward 2,000. CU increments only the minimum counter of the alias, so the packets go to the other rows and never touch the victim's bucket. In A1 the alias receives thousands of packets, eventually lifts its other rows, and then starts to increment the victim. CU therefore closes the cheap channel but not the expensive one. H2 predicted a constant factor of two; the measured factor is 1.11 for quiet victims. The hypothesis is refuted as stated and supported in a weaker, channel-specific form.

Keyed hashing. A fresh secret seed per window drops FSR to zero for A1 and A2 at every budget. The attacker's aliases were computed for the public seed, so they become random keys in the new window, which is exactly the spray of A0. Memory is unchanged and the only cost is one reseed per window. H3 is supported. The caveat is that keyed hashing does not erase the traffic: under A1 the aliases are still genuinely heavy, and the top-50 eviction remains 0.40 at a 5 percent budget because 20 aliases occupy slots. Keyed hashing converts a collision attack into an ordinary heavy-flow attack, which is a much less efficient attack but not a free one.

Verification. Exact verification of the candidates restores precision under A2 from 0.929 to 1.000 and removes ghost eviction from 0.10 to 0.00 at a 5 percent budget. The verifier sees the five framed victims, counts them exactly, and rejects them because their true count is zero. Under A1 it removes the five framed victims but leaves the 20 genuinely heavy aliases, so eviction falls only from 0.455 to 0.400. H4 is supported for collision framing and refuted as a cure for loud pollution. Verification answers the question "is this key heavy?" but not "is this key the source of the attack?".

Memory. The 8x defense uses four times the memory and moves the critical budget to 3.33 percent, a factor of 2.1. The attacker pays four times the precomputation, but the packet budget grows only linearly with depth. Buying robustness with memory is possible, but the exchange rate is poor: each additional factor of two in memory buys about 1.5 to 2 in budget, not immunity.

Exact counting. The exact defense is immune to A0, A1, and A2. It flags the same true heavy hitters as CMS and never frames a quiet key. It is not immune to A3. This is the control that separates sketch error from the network-layer problem.

!FIG figures_framing/fig2_defenses.png|6.6|Figure 2. Framing success rate under stealth framing (A2). (a) Unprotected estimators. CMS and CountSketch reach 1.0 at 2 percent; CU and HeavyKeeper stay at zero. (b) Protected deployments. Keyed hashing, verification, and exact counting stay at zero; the 8x-memory CMS reaches 1.0 at 5 percent.

!TABLE defenses|Table 6. Defense comparison. Critical budgets are percentages of the window; values above 10 are censored. FSR and precision are measured under A2 at a 2 percent budget. Eviction is measured under A2 at a 5 percent budget. HeavyKeeper's A1 entry refers to random bucket collisions; the targeted fingerprint attack is reported in Section 6.4.

### 6.4 H5: monotonicity and non-monotone channels

CMS and CU behaved as Lemma 1 predicts. In every run, including the largest attacks, no true heavy hitter fell below the threshold. A0, A1, and A2 changed precision, never recall. The property test in the artifact checks the lemma on random streams and confirms that CMS and CU never underestimate and that CU never exceeds CMS for the same seed.

CountSketch. CountSketch has a slightly lower critical budget than CMS, 1.56 versus 1.58 percent, because three aligned rows are enough to move the median. The difference is small because the estimator is noisy: the largest alias estimate at a 2 percent budget is 1,374, or 69 percent of the threshold, compared with 70 for CMS. The noise comes from sign cancellation among heavy keys, not from the attack. A direct source spoof at a 0.5 percent budget is flagged only 78.8 percent of the time, while CMS and exact counting flag it every time. CountSketch trades a cheaper framing cost for a worse threshold calibration, which is a poor trade for DDoS detection.

HeavyKeeper. Random aliasing does not frame HeavyKeeper: FSR is 0 under A2 and 0.075 on average under A1, and the small A1 residue comes from accidental fingerprint matches. A targeted search changes the picture. We computed one alias per victim in row 0 whose bucket and fingerprint both match the victim. The search needed 71 million hash evaluations for five victims, about 170 milliseconds on one core. Sending 2,000 packets per victim, 0.5 percent of the window in total, raised FSR to 0.675 with a 95 percent interval of 0.600 to 0.738. The quiet victims sit at 1,991 to 2,000, just below the threshold because background collisions decay a few counts; the two borderline victims are at about 3,000 and are always flagged. A sender that adds five percent more packets would clear the threshold for all five.

The HeavyKeeper result is the clearest example of a non-monotone trade. The exponential decay makes random collisions useless for inflation, but the estimate is a maximum over rows, and the fingerprint is only eight bits. One matching row is enough. The search cost is 256 times the cost of a bucket-only collision, still small: 16.7 million evaluations per alias, and the packet cost is one quarter of the CMS cost. A 16-bit fingerprint would raise the search to 65,536 times the bucket cost and make the channel much less attractive, but it would not close it.

The property test also shows the other side: HeavyKeeper overestimates 10 of 2,000 keys in a random stream with 400,000 updates, because a fingerprint collision can merge two flows. The clean-window precision of 0.941 is the same effect.

H5 is supported, with a correction to the prediction. Monotonicity does dictate the channel: CMS and CU cannot be made to underestimate, CountSketch can, and HeavyKeeper trades underestimation for a fingerprint channel. But the practical ranking is not "monotone is safer". CMS is the easiest to frame with loud traffic, while HeavyKeeper is the easiest to frame with a targeted fingerprint search.

### 6.5 H6: top-k eviction

Figure 3 isolates the ranking channel. Under A2 with CMS, the threshold rule is already saturated at a 2 percent budget, but the top-50 eviction is only 0.04. At 3 percent it is 0.085, and at 5 percent it reaches 0.10: five ghost keys enter the top-50 and push out five benign heavy hitters. The per-ghost cost is about 1 percent of the window, and a single ghost aimed at the 50th rank costs 0.58 percent. That is comparable to framing one victim, not cheaper.

The defenses split cleanly. Verification removes ghost eviction completely, because the verifier counts the ghost as zero. CU and keyed hashing also remove it, for the same reasons they remove stealth framing. The 8x defense delays it to 5 percent. Exact counting never has it. Under A1, however, eviction is 0.455 at a 5 percent budget and verification leaves 0.400, because the 20 loud aliases are genuinely heavy. No exact counter can call them ghosts.

H6 is partially supported. The top-k rule has a separate channel that survives threshold saturation and is invisible to threshold metrics. It is not cheaper than framing in our setting. The practical lesson is different from the prediction: top-k is dangerous not because eviction is cheap, but because a defender who reports only top-k can lose true heavy hitters while every threshold metric looks healthy.

!FIG figures_framing/fig3_eviction.png|6.4|Figure 3. Benign top-50 keys evicted under stealth framing (A2). CMS and CountSketch lose up to 10 percent of the list at a 5 percent budget. Verification, CU, and keyed hashing stay at zero. The 8x defense delays eviction to 5 percent. Exact counting is at zero.

Table 7 reports the paired differences. Verification, CU, and keyed hashing each reduce eviction under A2 by 0.100, with a 95 percent interval that does not cross zero and p < 0.001. The 8x defense reduces it by 0.060. Under A1, verification reduces eviction by only 0.055, and keyed hashing reduces FSR by 1.000, but neither removes the top-k pollution from the loud aliases.

!TABLE paired|Table 7. Paired comparisons at a 5 percent budget. Differences are per-seed means; intervals and one-sided p-values use 4,000 bootstrap resamples. All six comparisons remain significant at 0.05 after Holm correction.

### 6.6 H7: source spoofing and the limit of sketch defenses

A3 is the control that no sketch can pass. At a 0.5 percent budget, the victim is flagged by every defense in most seeds: CMS, CU, keyed hashing, verification, the 8x defense, and exact counting reach FSR 1.0. CountSketch reaches 0.788 and HeavyKeeper 0.962, but the misses are calibration noise, not protection. The victim's true count is above T, so the exact counter agrees with the attack. There is no collision to detect and no statistical anomaly to test. The packet really came from the victim's address, or from an attacker who is allowed to use it.

The critical budget for A3 is 0.34 percent, five times cheaper than CMS framing. The reason is simple: the attacker does not need d rows or a collision search. It needs T packets with the victim's address, and the network delivers them.

H7 is supported. Source address validation is not an optional add-on to sketch defenses; it is the precondition for the threat model in which sketches help. BCP 38 and BCP 84 are the relevant controls [16], [17]. A defender that deploys keyed hashing and verification but not SAV is protected against collision framing and open to the cheaper identity attack.

### 6.7 Hypothesis summary

Table 8 summarizes the verdicts. Two hypotheses are supported as stated (H3, H7). The other five hold in a qualified form: H1 needs a budget correction, H2, H4, and H6 are partial, and H5 needs a mechanism correction.

!TABLE verdicts|Table 8. Hypothesis verdicts and the evidence that decides them.

## 7. Discussion

The results suggest a different deployment priority from the one in the sketch literature. The cheapest effective control is not a better sketch. It is a per-window secret and an exact second look at the candidates.

A defender should reseed the hash functions every window and keep the seed secret until the window closes. The cost is one random 64-bit value per window and a rehash of the current keys, which is negligible compared with packet processing. The benefit is that a precomputed alias table becomes useless: the attacker's keys turn into uniform spray, and spray is three orders of magnitude less efficient than targeted aliasing. The seed must not leak through telemetry, logs, or an API that answers estimate queries. If the attacker can query the sketch, the model changes from B to A and keyed hashing alone is not enough; this is the regime studied by Ristache and Onak [20].

A defender should verify candidates before mitigation. The sketch is a candidate generator, not a judge. A verifier with a few thousand slots and a second pass over the window removes ghost framing and ghost eviction at a memory cost of about 0.25 megabytes for the parameters in this paper. The verifier cannot repair loud pollution, because the loud aliases are real heavy flows, but it prevents the much cheaper ghost attack. A production pipeline can implement the verifier as a small exact table, a Space-Saving summary, or a sampled packet store.

A defender should treat threshold and top-k as different products. The threshold rule has a protected recall of one under insertion-only CMS, so it fails by precision and by collateral blocking. The top-k rule can lose true heavy hitters even when every threshold metric is healthy. Reporting both, and requiring verification for the top-k list, closes the gap. A dashboard that shows only the top-k is the most fragile configuration in this study.

A defender should not buy robustness with memory alone. Quadrupling the memory moves the critical budget from 1.58 to 3.33 percent, a factor of 2.1, while the attacker's precomputation grows by four. That is a reasonable engineering trade if memory is free, but it is not a security boundary. At 10 percent budget the 8x defense is fully framed. The same holds for keyed hashing with a short seed or a predictable reseed schedule; the security comes from unpredictability, not from the number of counters.

The HeavyKeeper result deserves a separate recommendation. Eight-bit fingerprints are a 256-way side channel when the estimate is a maximum over rows. A defender who uses HeavyKeeper should either widen the fingerprint, verify the top-k candidates exactly, or treat the threshold estimate as a heuristic rather than a decision. The same caution applies to CountSketch: signed counters are robust in expectation but noisy on heavy-tailed traffic, and a threshold calibrated on average error can miss a real source at the boundary.

Finally, the comparison with deterministic summaries is worth stating. Misra-Gries and Space-Saving are immune to the adaptive-query attacks that break CMS, because they do not expose hash randomness in the same way [7], [8]. They are not immune to injection. An attacker who sends packets with chosen keys can fill a bounded summary with its own keys and evict true heavy hitters. Determinism solves a different problem. The monotonicity lemma in this paper is about counters, not about bounded summaries with replacement.

## 8. Limitations and Dual-Use Considerations

The main limitation is the workload. We use a Zipf stream with exact ground truth, not a packet trace. Zipf is a standard model for flow-size skew and it lets us vary one factor at a time, but real traffic has temporal correlation, a mix of protocols, and a long tail of small flows that a synthetic generator only approximates. The artifact uses a synthetic generator and does not include a trace loader; adding one is straightforward because the stream is a flat vector of keys, but we did not run CIC-IDS2017 or MAWI in this study [14], [15]. The conclusions about the relative cost of attacks and defenses should transfer, because the mechanisms depend on collisions rather than on the particular distribution. The absolute critical budgets would change with the heavy-tail exponent and the number of active keys.

The hash function is splitmix64, not a cryptographic hash. A cryptographic hash would raise the precomputation cost per alias and make the white-box assumption less realistic, but it would not change the collision economics: the attacker still searches a space of size w per row. The keyed defense uses a secret seed, which is the property that matters in the random-oracle model [26]. A production system should use a keyed cryptographic hash or a keyed universal family [28], and it should rotate the key carefully.

The attacks are static and the model is white-box. An adaptive attacker that queries the sketch could learn the seed and reduce the keyed defense to the axis-A regime. We did not test that regime, and our results should not be read as a claim about it. The adaptive literature already shows that CMS and HeavyKeeper can be broken under query access [19], [20]. The right conclusion is that keyed hashing is necessary but not sufficient when the attacker can query.

The benchmark uses one threshold and one k. The scaling is predictable: the framing cost is dT packets, so a larger threshold raises the cost linearly; a larger k makes eviction cheaper per slot because the weakest reported key has a lower count. A defender with a different φ or k should recompute the critical budget rather than reuse ours.

The HeavyKeeper fingerprint probe uses a simplified eight-bit fingerprint and a single row. Production implementations may use more bits, a different decay, or a different heap policy. The qualitative point, that a maximum-over-rows estimator with a short fingerprint has a cheaper inflation channel than a min-over-rows estimator, is robust to these details.

The work is defensive. All attacks run offline on synthetic data, no live network is touched, and the code is released to support measurement and defense. The attack recipes are standard collision search and are already implicit in the sketch-security literature; the new contribution is the cost accounting and the defense comparison. We do not include a botnet, a packet generator, or a deployment recipe. A reader who wants to reproduce the attack needs the same hash function and the same parameters, which is the point of the white-box model: the defense should not rely on the attacker's ignorance of the algorithm, only on the secrecy of the seed.

## 9. Conclusion

Sketches are a memory-efficient answer to a measurement problem, not a security primitive. Once the attacker controls the keys, the accuracy guarantee of CMS says nothing about the false positive rate under injection. This paper made that statement precise and measured its cost.

The analysis is short. Insertion-only CMS and CU cannot underestimate, so the attacker has two channels: framing and top-k displacement. Framing costs dT packets per victim and needs O(dw) precomputation. Spraying costs about Tw/N packets, which is 65 times the window in our configuration and three orders of magnitude more than targeted aliasing. Non-monotone estimators change the channel but do not remove it: CountSketch can be pushed down as well as up, and HeavyKeeper's eight-bit fingerprint is a cheap side channel when the estimate is a maximum over rows.

The measurements are consistent with the analysis. A 1.6 percent budget frames all five protected keys under CMS. Keyed hashing and exact verification remove collision framing. Conservative update removes stealth framing but not loud framing. Four times the memory buys a factor of 2.1 in budget. HeavyKeeper resists random collisions but falls to a fingerprint-aware search at 0.5 percent. Spoofing the victim's own address defeats every defense at 0.5 percent, including exact counting.

The practical conclusion is a layered one. Reseed the hash functions every window, verify the candidates before mitigation, report both threshold and top-k, calibrate non-monotone estimators, and deploy source address validation. The most expensive part of the attack is not the sketch. It is the defender's assumption that the stream is honest.

## Acknowledgments

I thank Rustamova Dinara Kosheevna for supervising this work, for insisting on a precise separation between injection and adaptive-query attacks, and for comments that reshaped the threat model and the presentation of the results. I also thank the teachers of the Professional Lyceum No. 99 for their support. The remaining errors are mine.

## References

!REFERENCES
[1] J. Mirkovic and P. Reiher, "A taxonomy of DDoS attack and DDoS defense mechanisms," ACM SIGCOMM Computer Communication Review, vol. 34, no. 2, pp. 39-53, 2004.
[2] G. Cormode and S. Muthukrishnan, "An improved data stream summary: The count-min sketch and its applications," Journal of Algorithms, vol. 55, no. 1, pp. 58-75, 2005.
[3] C. Estan and G. Varghese, "New directions in traffic measurement and accounting: Focusing on the elephants, ignoring the mice," ACM Transactions on Computer Systems, vol. 21, no. 3, pp. 270-313, 2003.
[4] M. Charikar, K. Chen, and M. Farach-Colton, "Finding frequent items in data streams," Theoretical Computer Science, vol. 312, no. 1, pp. 3-15, 2004.
[5] J. Gong, T. Yang, H. Zhang, H. Li, S. Uhlig, S. Chen, L. Uden, and X. Li, "HeavyKeeper: An accurate algorithm for finding top-k elephant flows," in Proc. USENIX Annual Technical Conference, 2018, pp. 909-921.
[6] G. Cormode and M. Hadjieleftheriou, "Methods for finding frequent items in data streams," The VLDB Journal, vol. 19, no. 1, pp. 3-20, 2010.
[7] A. Metwally, D. Agrawal, and A. El Abbadi, "Efficient computation of frequent and top-k elements in data streams," in Proc. International Conference on Database Theory, 2005.
[8] J. Misra and D. Gries, "Finding repeated elements," Science of Computer Programming, vol. 2, no. 2, pp. 143-152, 1982.
[9] M. Yu, L. Jose, and R. Miao, "Software defined traffic measurement with OpenSketch," in Proc. USENIX NSDI, 2013.
[10] M. Moshref, M. Yu, R. Govindan, and A. Vahdat, "SCREAM: Sketch resource allocation for software-defined measurement," in Proc. ACM CoNEXT, 2015.
[11] V. Sivaraman, S. Narayana, O. Rottenstreich, S. Muthukrishnan, and J. Rexford, "Heavy-hitter detection entirely in the data plane," in Proc. ACM SOSR, 2017, pp. 26-32.
[12] T. Yang, J. Jiang, P. Liu, Q. Huang, J. Gong, Y. Zhou, R. Miao, X. Li, and S. Uhlig, "Elastic sketch: Adaptive and fast network-wide measurements," in Proc. ACM SIGCOMM, 2018.
[13] L. Breslau, P. Cao, L. Fan, G. Phillips, and S. Shenker, "Web caching and Zipf-like distributions: Evidence and implications," in Proc. IEEE INFOCOM, 1999, pp. 126-134.
[14] I. Sharafaldin, A. H. Lashkari, and A. A. Ghorbani, "Toward generating a new intrusion detection dataset and intrusion traffic characterization," in Proc. International Conference on Information Systems Security and Privacy, 2018, pp. 108-116.
[15] MAWI Working Group, "MAWI traffic archive," http://mawi.wide.ad.jp/mawi/, accessed December 2026.
[16] P. Ferguson and D. Senie, "Network ingress filtering: Defeating denial of service attacks which employ IP source address spoofing," RFC 2827 / BCP 38, 2000.
[17] F. Baker and P. Savola, "Ingress filtering for multihomed networks," RFC 3704 / BCP 84, 2004.
[18] S. Savage, D. Wetherall, A. Karlin, and T. Anderson, "Practical network support for IP traceback," in Proc. ACM SIGCOMM, 2000, pp. 295-306.
[19] S. Markelon, M. Filic, and T. Shrimpton, "Compact frequency estimators in adversarial environments," in Proc. ACM SIGSAC Conference on Computer and Communications Security, 2023.
[20] D. Ristache and K. Onak, "The adaptive use of Count-Min Sketch: What is safe and what is not?" in Proc. ACM SIGKDD Conference on Knowledge Discovery and Data Mining, 2025.
[21] O. Ben-Eliezer, R. Jayaram, D. P. Woodruff, and E. Yogev, "A framework for adversarially robust streaming algorithms," Journal of the ACM, vol. 69, no. 2, article 17, 2022.
[22] D. Clayton, C. Patton, and T. Shrimpton, "Probabilistic data structures in adversarial environments," in Proc. ACM SIGSAC Conference on Computer and Communications Security, 2019.
[23] E. Cohen, J. Nelson, T. Sarlos, and U. Stemmer, "Tricking the hashing trick: A tight lower bound on the robustness of CountSketch to adaptive inputs," in Proc. AAAI Conference on Artificial Intelligence, 2023.
[24] S. Yang, S. M. M. Mirnajafizadeh, S. Kim, R. Jang, and D. Nyang, "Enhancing resiliency of sketch-based security via LSB sharing-based dynamic late merging," arXiv:2503.11777, 2025.
[25] J. L. Carter and M. N. Wegman, "Universal classes of hash functions," Journal of Computer and System Sciences, vol. 18, no. 2, pp. 143-154, 1979.
[26] P. Rogaway, "Random oracles are practical: A paradigm for designing efficient protocols," in Proc. ACM Conference on Computer and Communications Security, 1993, pp. 62-73.
[27] M. Mitzenmacher and E. Upfal, Probability and Computing: Randomized Algorithms and Probabilistic Analysis. Cambridge University Press, 2005.
[28] J. Katz and Y. Lindell, Introduction to Modern Cryptography, 3rd ed. CRC Press, 2020.
[29] G. Cormode, "Data sketching," Communications of the ACM, vol. 60, no. 9, pp. 48-55, 2017.
[30] V. Paxson, "An analysis of using reflectors for distributed denial-of-service attacks," ACM SIGCOMM Computer Communication Review, vol. 31, no. 3, pp. 38-47, 2001.

## Appendix A. Artifact and Reproduction

The artifact is a self-contained C++20 repository. It has no external dependencies beyond the standard library.

The repository is at https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter. The layout is:

!CODE
sketch-robust-bench/
  include/sketches/   common.hpp, cms.hpp, cms_cu.hpp, count_sketch.hpp,
                      heavy_keeper.hpp, top_tracker.hpp
  include/attacker.hpp
  src/bench.cpp
  tests/property_tests.cpp
  python/analyze.py, python/plots.py
  configs/main.yaml
  scripts/run_grid.sh
  results/
  paper/

The full experiment is reproduced with the following commands. The precomputation step builds the alias tables; the run step executes one seed; the grid script parallelizes sixteen seeds and concatenates the CSV; the analysis and plotting scripts rebuild every table and figure.

!CODE
g++ -O3 -march=native -std=c++20 -Iinclude src/bench.cpp -o bench
./bench precompute results/aliases.bin 65536 8 2000
./bench precompute results/aliases_wide.bin 131072 8 2000
seq 0 15 | xargs -P 8 -I{} ./bench run {} results/runs_seed{}.csv results/aliases.bin
./bench hkprobe results/hkprobe.csv
./bench throughput results/throughput.csv
python3 python/analyze.py
python3 python/plots.py

On the six-core machine used for the paper, the two precomputation steps take about three minutes, the sixteen seeds take about six minutes with eight parallel workers, and the analysis takes less than a minute. The raw CSV has one row per seed, attack, budget, and defense, with the columns seed, attack, ρ, defense, fsr, precision, recall, eviction, alias visibility, memory, time, and attack packets. The `results/` directory in the artifact contains the exact CSV used for the figures, so the plots can be regenerated without rerunning the benchmark.

The property test checks the monotonicity lemma and the CU bound:

!CODE
g++ -O2 -std=c++20 -Iinclude tests/property_tests.cpp -o property_tests
./property_tests

It prints the number of keys that violate each property and exits with a nonzero status on failure. On the reference run it reports zero underestimates for CMS and CU, zero cases where CU exceeds CMS, and a small number of HeavyKeeper overestimates caused by fingerprint collisions.

### A.1 Reproducibility checklist

- Compiler and flags: g++ 13.2, C++20, -O3 -march=native, no external libraries.
- Machine: six-core x86-64 desktop, 16 GB of RAM; the grid runs eight workers, while throughput is measured on one pinned core.
- Seeds: 0 to 15 for every attack, budget, and defense; the seed is the first column of the raw CSV.
- Alias tables: results/aliases.bin and results/aliases_wide.bin, with the hash counts and wall-clock times in results/precompute.csv.
- Raw results: results/runs.csv, one row per run, plus results/hkprobe.csv for the fingerprint probe.
- Derived results: results/summary.csv, results/critical.csv, and results/paired.csv, all regenerated by python/analyze.py.
- Figures: python/plots.py writes the five PNG files used in this paper from the summary CSV.
- Tests: tests/property_tests.cpp checks the monotonicity lemma and the CU bound; the reference run passes.

The artifact is released for research and defensive use. The benchmark does not include a traffic generator that can be pointed at a live network, and the attack code is limited to offline key selection against a local sketch.
