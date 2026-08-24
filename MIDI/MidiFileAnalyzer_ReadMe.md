# MIDI Scale-Section Analysis Algorithm (Detailed)

This notebook analyzes a MIDI file and estimates **major** and **minor** scale sections over time. The pipeline is designed to be robust for real-world MIDI, including ties in top-note selection, chromatic penalties, low-confidence rejection, and context-based smoothing.

## 1. Inputs and Outputs

### Input
- A MIDI file loaded as bytes.

### Core Outputs
- Global pitch-class histogram (12 bins: C..B).
- Top-7 pitch-class binary vector(s), including tie variants.
- Time-stamped note-on event stream (tempo-aware, channel 9 excluded).
- Per-channel note-on statistics for all channels except channel 10.
- Combined segment rows with scale detection metadata.
- Final section vectors:
  - `major_segments`: each section includes scale name, confidence, start time, end time.
  - `minor_segments`: same structure.

### External Deliverables (outside class)
- CSV export of combined/annotated segments.
- Plots: pitch-class histogram, channel-usage histogram, note timeline, final scale-section timeline.

## 2. Event Filtering and Normalization

The analysis only considers messages where:
- `msg.type == "note_on"`
- `msg.velocity > 0`
- `msg.channel != 9` (MIDI percussion channel excluded)

This keeps melodic/harmonic content and removes drum events from all stages consistently.

## 3. Global Pitch-Class Profile

All note-on events are reduced to pitch class (`note % 12`) and counted. In parallel, note-on counts are also accumulated per MIDI channel, still excluding channel 10.

This yields:
- `note_counts[12]` for histogram and global pitch distribution.
- `channel_note_counts[16]` for per-channel note-on usage statistics, with channel 10 omitted from the displayed histogram.
- Candidate top-7 pitch-class sets for timeline/top-vs-non-top labeling.

## 4. Top-7 Vector Construction with Tie Handling

Function: `build_top7_vectors_from_counts(counts)`

Algorithm:
1. Sort counts descending and find the 7th-rank cutoff value.
2. Include all notes strictly above cutoff.
3. For notes equal to cutoff, determine how many are still needed.
4. If boundary is ambiguous, keep **two valid edge variants** (`selected_a`, `selected_b`).
5. Convert each selected set to a 12-length binary vector.

Why this matters: if the 7th slot is tied, the algorithm preserves multiple valid interpretations instead of forcing one arbitrary choice.

## 5. Tempo-Aware Timeline Construction

Merged-track traversal is used with tempo updates:
- Start with default tempo = 500000 microseconds/beat (120 BPM).
- Update elapsed time using `mido.tick2second(...)`.
- On `set_tempo`, update current tempo for subsequent events.

Result: every analyzed note event receives an absolute time in seconds.

## 6. Windowing Strategy (Time-Based)

Window parameters:
- `sequence_time_window_seconds = 5.0`
- `minimum_window_note_count = 20`

For each start event:
1. Build a 5-second window.
2. If the window has fewer than 20 notes, extend once by another 5 seconds.
3. Compute non-top ratio and top ratio within the window.
4. Keep windows that pass configurable thresholds for each segment kind (`top` / `non_top`).

This captures both dense and sparse passages while staying time-aligned.

## 7. Scale Scoring per Window

Function: `detect_scales_from_counts(...)`

Templates:
- Weighted major template (12 bins).
- Weighted minor template (12 bins).

For each root shift (0..11):
1. Rotate template to test a tonic.
2. Compute in-scale support via weighted correlation.
3. Compute off-scale mass from zero-template bins.
4. Compute missing-note penalty for expected template bins not present in data.

Composite score:
$$
\text{score} = \text{in\_scale\_score} - (w_{off}^{eff} \cdot \text{off\_scale\_score}) - (w_{miss} \cdot \text{missing\_note\_score})
$$

Adaptive off-scale weight:
$$
w_{off}^{eff} = w_{off} \cdot \left(1 + s_{adapt} \cdot (r_{off})^{p}\right),\quad r_{off}=\frac{\text{off\_scale\_score}}{\text{total\_notes}}
$$

Threshold rule:
- Keep a **valid best** only if `off_scale_ratio <= off_scale_reject_threshold`.
- If no valid candidate exists, use fallback best but mark as `No Clear Match (...)` with confidence 0.

Confidence normalization:
$$
\text{confidence} = \text{clamp}\left(100 \cdot \frac{\text{chosen\_score}}{\text{max\_possible\_score}}, 0, 100\right)
$$

## 8. Segment Row Generation and Merging

Each qualifying window variant emits a segment row containing:
- time bounds, note-index bounds, top/non-top percentages
- selected top-7 notes/vector
- best major/minor labels, scores, confidences

Then `combine_segment_rows(...)` merges adjacent rows that share signature:
- same segment kind
- same variant index
- same major and minor labels
- contiguous or touching note-index span

Merged rows retain min/max confidence and percentages across merged windows.

## 9. Contextual Stabilization of Scale Labels

Function: `annotate_dominant_scale_context(...)`

This stage reduces noisy short-term label flips using multiple mechanisms:
1. **Weighted global winner** per segment kind (duration × confidence voting).
2. **Local majority** in a time neighborhood around each row.
3. **Filtered scale choice** based on confidence and majority ratios.
4. **Run smoothing**: short/weak runs are replaced by neighboring or global context.
5. **Dominant-section enforcement**: weak modulations collapse to dominant scale.
6. **Section indexing**: final contiguous runs get section IDs for major and minor families.

Result: musically more stable final section labels.

## 10. Class API and Responsibility Split

Class: `MidiScaleAnalyzer`
- `analyze(midi_bytes)` runs the full analysis pipeline and updates internal state.
- `get_major_segments()` returns final major section vector.
- `get_minor_segments()` returns final minor section vector.
- Additional getters expose combined rows, note events, and per-channel statistics.

Outside-class helpers:
- CSV writing and all plotting remain external by design.
- This keeps analysis logic reusable and side effects (I/O/visualization) separate.

## 11. Plot Semantics

- Histogram: global pitch-class activity and top-7 vector display.
- Channel histogram: note-on count per MIDI channel, excluding channel 10.
- Note timeline: top vs non-top note events over time.
- Final section plot:
  - lanes for top/non-top × major/minor
  - section labels and confidence
  - global summary text
  - color mapping by detected scale

## 12. Practical Notes

- Channel 9 exclusion is applied consistently in all analysis stages.
- Tie variants are preserved to avoid losing valid harmonic interpretations.
- Confidence and off-scale thresholds are tunable for stricter/looser behavior.
- Time-window + context smoothing makes output stable enough for section-level interpretation.