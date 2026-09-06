/**
*	@file		MidiFileAnalyzer.cpp
*	@author		Nahum Budin
*	@date		14-Aug-2026
*	@version	1.0
*
*	@brief		MIDI files analyzer is an extended version of musical scales analysis introduced
*				in the MidiFile parse function.
*				It is used to analyze the MIDI file and extract information about the musical scales 
*				used in the file, including identifying modulations segments, where the basic scale
*				may be changed, as well as other information such as the least used channels, and 
*				the number of notes played in each channel.
*				It is based on originally developed code in Python, generated as part of a reaserch project
*				using Jupither Notebook on August 2026, and later translated to Koltin and C++ for integration 
*				into the TilTune Player project.
*				For more information refer to the MidiFileAnalyzer_README.md file in the research project folder.
*
*	History:\n
*
*/

#include "MidiFileAnalyzer.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace {

	// Helper used to keep C++ output precision aligned with Python rounding.
	double RoundTo(double value, int decimals) {
		const double scale = std::pow(10.0, static_cast<double>(decimals));
		return std::round(value * scale) / scale;
	}

	// Utility serializer for compact vector display fields such as top_7_vector.
	std::string JoinInts(const std::vector<int>& values, const std::string& separator) {
		std::ostringstream out;
		for (size_t i = 0; i < values.size(); ++i) {
			if (i > 0) {
				out << separator;
			}
			out << values[i];
		}
		return out.str();
	}

	// Python version marks unclear scales with this prefix; preserve that contract.
	bool starts_with_no_clear_match(const std::string& value) {
		return value.rfind("No Clear Match", 0) == 0;
	}

}  // namespace

MidiFileAnalyzer::MidiFileAnalyzer(
    double non_top_7_percentage,
	double top_7_percentage,
	double sequence_time_window_seconds,
	int minimum_window_note_count,
	double off_scale_penalty_weight,
	double adaptive_penalty_strength,
	double nonlinear_penalty_power,
	double off_scale_reject_threshold,
	double missing_note_penalty_weight)
	: note_names_({ "C", "C#", "D", "Db", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" })
	, non_top_7_percentage_(non_top_7_percentage)
	, top_7_percentage_(top_7_percentage)
	, sequence_time_window_seconds_(sequence_time_window_seconds)
	, minimum_window_note_count_(minimum_window_note_count)
	, off_scale_penalty_weight_(off_scale_penalty_weight)
	, adaptive_penalty_strength_(adaptive_penalty_strength)
	, nonlinear_penalty_power_(nonlinear_penalty_power)
	, off_scale_reject_threshold_(off_scale_reject_threshold)
	, missing_note_penalty_weight_(missing_note_penalty_weight)
	, note_counts_(12, 0)
	, channel_note_counts_(16, 0)
	, top_pitch_classes_for_timeline_(12, false) {}

void MidiFileAnalyzer::analyze(std::vector<std::vector<MidiFileEvent>> events, int tic_per_beat, double bpm) {
	// Phase 0: validate static parameters before mutating state.
	validate_parameters();

	// Phase 1: global histogram over analyzable note_on events.
	note_counts_.assign(12, 0);
	channel_note_counts_.assign(16, 0);

	for (const auto& track : events) {
		for (const auto& event : track) {
			if (!is_note_on_for_analysis(event)) {
				continue;
			}
			note_counts_[event.note_number % 12] += 1;
			if (event.channel < channel_note_counts_.size()) {
				channel_note_counts_[event.channel] += 1;
			}
		}
	}

	// Phase 2: derive top-7 sets/vectors, including tie variants at the cutoff.
	selected_sets_.clear();
	vectors_.clear();
	build_top_7_vectors_from_counts(note_counts_, selected_sets_, vectors_);

	// Union all top-7 variants so timeline events can be labeled top/non-top.
	top_pitch_classes_for_timeline_.assign(12, false);
	for (const auto& selected : selected_sets_) {
		for (int pitch_class : selected) {
			if (pitch_class >= 0 && pitch_class < static_cast<int>(top_pitch_classes_for_timeline_.size())) {
				top_pitch_classes_for_timeline_[pitch_class] = true;
			}
		}
	}

	// Phase 3: build a chronological note-on timeline in seconds.
	note_on_events_ = build_note_on_events(events, tic_per_beat, bpm);

	// Phase 4: create windows, then merge adjacent windows with same signature.
	auto segment_rows = build_segment_rows(note_on_events_);
	auto combined_rows = combine_segment_rows(segment_rows);
	std::sort(combined_rows.begin(),
		combined_rows.end(),
		[](const segment_row& a, const segment_row& b) {
			if (a.start_time_seconds != b.start_time_seconds) {
				return a.start_time_seconds < b.start_time_seconds;
			}
			if (a.end_time_seconds != b.end_time_seconds) {
				return a.end_time_seconds < b.end_time_seconds;
			}
			if (a.segment_kind != b.segment_kind) {
				return a.segment_kind < b.segment_kind;
			}
			return a.variant_index < b.variant_index;
		});

	// Phase 5: context-aware smoothing and final section extraction.
	combined_segment_rows_ = annotate_dominant_scale_context(combined_rows);
	major_segments_ = build_scale_sections(combined_segment_rows_, true);
	minor_segments_ = build_scale_sections(combined_segment_rows_, false);
}

void MidiFileAnalyzer::process_scale_sections()
{
	int segment_scale_num;
	int scale_mode;
	int segment_index = 0;
	
	// Get num of segments for major and minor scales
	int num_major_segments = static_cast<int>(major_segments_.size());
	int num_minor_segments = static_cast<int>(minor_segments_.size());
	
	if (num_major_segments != num_minor_segments) 
	{
		// Handle the case where the number of major and minor segments differ.
		// This could involve logging a warning, throwing an exception, or some other logic.
		printf("Warning: Number of major segments (%d) does not match number of minor segments (%d)\n", num_major_segments, num_minor_segments);
	}
	
	// Sort the segments by start time to ensure they are in chronological order.
	std::sort(major_segments_.begin(), major_segments_.end(), 
		[](const scale_section& a, const scale_section& b) {
		return a.start_time_seconds < b.start_time_seconds;
	});
	
	std::sort(minor_segments_.begin(),
		minor_segments_.end(),
		[](const scale_section& a, const scale_section& b) {
			return a.start_time_seconds < b.start_time_seconds;
		});
	
	// Set 1st segment start time to 0.0 if it is not already.
	if (!major_segments_.empty() && major_segments_.front().start_time_seconds > 0.0) 
	{
		major_segments_.front().start_time_seconds = 0.0;
	}
	
	if (!minor_segments_.empty() && minor_segments_.front().start_time_seconds > 0.0) 
	{
		minor_segments_.front().start_time_seconds = 0.0;
	}
	
	// Calculate average confidence level
	float avarage_major_confidence = 0.0;
	for (const auto& segment : major_segments_) 
	{
		avarage_major_confidence += segment.confidence;
	}
	
	if (!major_segments_.empty()) 
	{
		avarage_major_confidence /= static_cast<float>(major_segments_.size());
	}
	
	float avarage_minor_confidence = 0.0;
	for (const auto& segment : minor_segments_) 
	{
		avarage_minor_confidence += segment.confidence;
	}
	
	if (!minor_segments_.empty()) 
	{
		avarage_minor_confidence /= static_cast<float>(minor_segments_.size());
	}
	
	// Set dominant segments - TODO: assume average value represents all segments
	std::vector<scale_section>* dominant_segments = nullptr;
		
	if (avarage_major_confidence >= avarage_minor_confidence) {
		dominant_segments = &major_segments_;
	}
	else 
	{
		dominant_segments = &minor_segments_;
	}
	
	// Resolve segments time overlying.
	for (size_t i = 1; i < dominant_segments->size(); ++i) 
	{
		if ((*dominant_segments)[i].start_time_seconds < (*dominant_segments)[i - 1].end_time_seconds) 
		{
			// Adjust the start time of the current segment to be after the previous segment's end time.
			(*dominant_segments)[i].start_time_seconds = (*dominant_segments)[i - 1].end_time_seconds;
		}
	}
	
	// Convert dominant segments to simple_scale_segments for output.
	
	
	simple_scale_segments.clear();
	
	if (dominant_segments != nullptr) 
	{
		simple_scale_segments.reserve(dominant_segments->size());
		
		for (const auto& segment : *dominant_segments)
		{
			auto it = std::find(note_names_.begin(), note_names_.end(), segment.scale.substr(0, segment.scale.find(' ')));
			if (it != note_names_.end()) 
			{
				segment_scale_num = static_cast<int>(std::distance(note_names_.begin(), it));
			} 
			else 
			{
				segment_scale_num = 5; // C as default if not found
			}
			
			if (segment.scale.find("Major") != std::string::npos) 
			{
				scale_mode = 0; // Major
			} 
			else if (segment.scale.find("Minor") != std::string::npos) 
			{
				scale_mode = 1; // Minor
			} 
			else 
			{
				scale_mode = 0; // Default to Major if not found
			}
			
			simple_scale_segments.push_back( {
				segment_index,
				segment.scale,
				scale_mode,
				segment.start_time_seconds,
				segment.confidence,
			});			
			
			segment_index++;
		}
	}
	else 
	{
		// No dominant segments found, create a default segment.
		simple_scale_segments.push_back( {
			0,
			"C Major",
			0,
			// Major
			0.0,
			0.0,
		});
	}
}

std::vector<simple_scale_segment_t> MidiFileAnalyzer::get_simple_scale_segments()
{
	return simple_scale_segments;
}

const std::vector<int>& MidiFileAnalyzer::note_counts() const { return note_counts_; }
const std::vector<int>& MidiFileAnalyzer::channel_note_counts() const { return channel_note_counts_; }
const std::vector<std::vector<int>>& MidiFileAnalyzer::vectors() const { return vectors_; }
const std::vector<MidiFileAnalyzer::note_on_event>& MidiFileAnalyzer::note_on_events() const { return note_on_events_; }
const std::vector<MidiFileAnalyzer::segment_row>& MidiFileAnalyzer::combined_segment_rows() const {
	return combined_segment_rows_;
}
const std::vector<MidiFileAnalyzer::scale_section>& MidiFileAnalyzer::major_segments() const {
	return major_segments_;
}
const std::vector<MidiFileAnalyzer::scale_section>& MidiFileAnalyzer::minor_segments() const {
	return minor_segments_;
}

bool MidiFileAnalyzer::is_note_on_for_analysis(const MidiFileEvent& event) const {
	// MIDI note-on is command 0x90; channel 9 (10th channel) is percussion.
	return event.event_command == 0x90 && event.velocity > 0 && event.channel != 9;
}

void MidiFileAnalyzer::validate_parameters() const {
	// Parameter checks mirror the Python implementation's guardrails.
	if (sequence_time_window_seconds_ <= 0.0) {
		throw std::invalid_argument("sequence_time_window_seconds must be positive");
	}
	if (off_scale_penalty_weight_ < 0.0) {
		throw std::invalid_argument("off_scale_penalty_weight must be non-negative");
	}
	if (adaptive_penalty_strength_ < 0.0) {
		throw std::invalid_argument("adaptive_penalty_strength must be non-negative");
	}
	if (nonlinear_penalty_power_ <= 0.0) {
		throw std::invalid_argument("nonlinear_penalty_power must be greater than zero");
	}
	if (off_scale_reject_threshold_ < 0.0 || off_scale_reject_threshold_ > 1.0) {
		throw std::invalid_argument("off_scale_reject_threshold must be between 0 and 1");
	}
	if (missing_note_penalty_weight_ < 0.0) {
		throw std::invalid_argument("missing_note_penalty_weight must be non-negative");
	}
}

void MidiFileAnalyzer::build_top_7_vectors_from_counts(
    const std::vector<int>& counts,
	std::vector<std::vector<int>>& selected_sets,
	std::vector<std::vector<int>>& vectors_out) const {
	if (counts.size() != 12) {
		throw std::invalid_argument("counts must contain exactly 12 pitch classes");
	}

	std::vector<int> sorted_counts = counts;
	std::sort(sorted_counts.begin(), sorted_counts.end(), std::greater<int>());
	// The 7th ranked count defines the selection boundary.
	const int seventh_count = sorted_counts[6];

	std::vector<int> above_indices;
	std::vector<int> equal_indices;
	for (int i = 0; i < 12; ++i) {
		if (counts[i] > seventh_count) {
			above_indices.push_back(i);
		}
		else if (counts[i] == seventh_count) {
			equal_indices.push_back(i);
		}
	}

	const int needs_from_equal = 7 - static_cast<int>(above_indices.size());

	selected_sets.clear();
	vectors_out.clear();

	auto push_selected = [&](const std::vector<int>& selected) {
		selected_sets.push_back(selected);
		std::vector<int> vector(12, 0);
		for (int idx : selected) {
			if (idx >= 0 && idx < 12) {
				vector[idx] = 1;
			}
		}
		vectors_out.push_back(vector);
	};

	if (needs_from_equal <= 0 || static_cast<int>(equal_indices.size()) <= needs_from_equal) {
		// No ambiguity at boundary: deterministic single top-7 set.
		std::vector<int> selected = above_indices;
		for (int i = 0; i < std::max(0, needs_from_equal); ++i) {
			selected.push_back(equal_indices[i]);
		}
		push_selected(selected);
		return;
	}

	std::vector<int> selected_a = above_indices;
	for (int i = 0; i < needs_from_equal; ++i) {
		selected_a.push_back(equal_indices[i]);
	}

	std::vector<int> selected_b = above_indices;
	for (int i = static_cast<int>(equal_indices.size()) - needs_from_equal;
	     i < static_cast<int>(equal_indices.size());
	     ++i) {
		selected_b.push_back(equal_indices[i]);
	}

	std::sort(selected_a.begin(), selected_a.end());
	std::sort(selected_b.begin(), selected_b.end());

	// Ambiguous tie at the 7th slot: keep two edge variants.
	push_selected(selected_a);
	if (selected_a != selected_b) {
		push_selected(selected_b);
	}
}

MidiFileAnalyzer::scale_match MidiFileAnalyzer::best_scale_match(
    const std::vector<double>& template_weights,
	const std::string& scale_label,
	const std::vector<int>& counts) const {
	// Convert to floating point once for stable score math.
	const std::vector<double> note_counts_array(counts.begin(), counts.end());

	double total_note_count = 0.0;
	for (double value : note_counts_array) {
		total_note_count += value;
	}

	std::vector<double> sorted_counts_desc = note_counts_array;
	std::vector<double> sorted_template_desc = template_weights;
	std::sort(sorted_counts_desc.begin(), sorted_counts_desc.end(), std::greater<double>());
	std::sort(sorted_template_desc.begin(), sorted_template_desc.end(), std::greater<double>());

	// Upper bound used to normalize confidence into [0, 100].
	double max_possible_score = 0.0;
	for (size_t i = 0; i < sorted_counts_desc.size(); ++i) {
		max_possible_score += sorted_counts_desc[i] * sorted_template_desc[i];
	}

	double best_valid_score = -std::numeric_limits<double>::infinity();
	int best_valid_root = -1;
	double best_valid_ratio = 1.0;

	double fallback_score = -std::numeric_limits<double>::infinity();
	int fallback_root = 0;
	double fallback_ratio = 1.0;

	for (int shift = 0; shift < 12; ++shift) {
		// Rotate template to test each tonic candidate.
		std::vector<double> rotated(12, 0.0);
		for (int i = 0; i < 12; ++i) {
			rotated[(i + shift) % 12] = template_weights[i];
		}

		double in_scale_score = 0.0;
		double off_scale_score = 0.0;
		double missing_note_score = 0.0;

		for (int i = 0; i < 12; ++i) {
			// in_scale_score rewards support on template-weighted tones.
			in_scale_score += note_counts_array[i] * rotated[i];
			// off_scale_score penalizes activity where template says zero.
			if (rotated[i] == 0.0) {
				off_scale_score += note_counts_array[i];
			}
			// missing_note_score penalizes absent but expected tones.
			if (rotated[i] > 0.0 && note_counts_array[i] == 0.0) {
				missing_note_score += rotated[i];
			}
		}

		const double off_scale_ratio = total_note_count > 0.0 ? off_scale_score / total_note_count : 0.0;
		const double effective_penalty_weight = off_scale_penalty_weight_ *
		    (1.0 + adaptive_penalty_strength_ * std::pow(off_scale_ratio, nonlinear_penalty_power_));

		const double score = in_scale_score - (effective_penalty_weight * off_scale_score) -
		                     (missing_note_penalty_weight_ * missing_note_score);

		if (score > fallback_score) {
			fallback_score = score;
			fallback_root = shift;
			fallback_ratio = off_scale_ratio;
		}

		if (off_scale_ratio <= off_scale_reject_threshold_ && score > best_valid_score) {
			best_valid_score = score;
			best_valid_root = shift;
			best_valid_ratio = off_scale_ratio;
		}
	}

	// If every root violates the off-scale threshold, keep fallback but mark unclear.
	const bool rejected_by_threshold = best_valid_root == -1;
	const double chosen_score = rejected_by_threshold ? fallback_score : best_valid_score;
	const int chosen_root = rejected_by_threshold ? fallback_root : best_valid_root;
	const double chosen_ratio = rejected_by_threshold ? fallback_ratio : best_valid_ratio;

	double bounded_confidence = max_possible_score > 0.0 ? 100.0 * chosen_score / max_possible_score : 0.0;
	bounded_confidence = std::max(0.0, std::min(100.0, bounded_confidence));

	scale_match match;
	match.scale_type = scale_label;
	match.root_index = chosen_root;
	match.scale_name = rejected_by_threshold ? ("No Clear Match (" + scale_label + ")")
	                                         : (note_names_[chosen_root] + " " + scale_label);
	match.score = chosen_score;
	match.confidence = rejected_by_threshold ? 0.0 : bounded_confidence;
	match.off_scale_ratio = chosen_ratio;
	match.rejected_by_threshold = rejected_by_threshold;
	return match;
}

std::pair<MidiFileAnalyzer::scale_match, MidiFileAnalyzer::scale_match>
MidiFileAnalyzer::detect_scales_from_counts(const std::vector<int>& counts) const {
	static const std::vector<double> kMajorTemplate = { 5.0, 0.0, 2.0, 0.0, 3.5, 2.0, 0.0, 4.0, 0.0, 2.0, 0.0, 2.0 };
	static const std::vector<double> kMinorTemplate = { 5.0, 0.0, 2.0, 3.5, 0.0, 2.0, 0.0, 4.0, 2.0, 0.0, 0.0, 2.0 };

	return {
		best_scale_match(kMajorTemplate, "Major", counts),
		best_scale_match(kMinorTemplate, "Minor", counts),
	};
}

std::vector<MidiFileAnalyzer::note_on_event> MidiFileAnalyzer::build_note_on_events(
    const std::vector<std::vector<MidiFileEvent>>& events,
	int tic_per_beat,
	double bpm) const {
	// Flatten tracks first, then sort globally by start tick.
	std::vector<const MidiFileEvent*> all_events;
	for (const auto& track : events) {
		for (const auto& event : track) {
			all_events.push_back(&event);
		}
	}

	std::sort(all_events.begin(),
		all_events.end(),
		[](const MidiFileEvent* a, const MidiFileEvent* b) {
			return a->start_time < b->start_time;
		});

	// Caller supplies bpm and ticks-per-beat. Use safe fallbacks if invalid.
	const double safe_bpm = bpm > 0.0 ? bpm : 120.0;
	const int safe_ticks_per_beat = tic_per_beat > 0 ? tic_per_beat : 480;
	const double seconds_per_tick = 60.0 / (safe_bpm * static_cast<double>(safe_ticks_per_beat));

	std::vector<note_on_event> note_events;
	note_events.reserve(all_events.size());

	for (const MidiFileEvent* event : all_events) {
		if (!is_note_on_for_analysis(*event)) {
			continue;
		}

		const int pitch_class = static_cast<int>(event->note_number % 12);
		const bool is_top = pitch_class >= 0 && pitch_class < 12 && top_pitch_classes_for_timeline_[pitch_class];

		note_on_event note_event;
		note_event.time_seconds = static_cast<double>(event->start_time) * seconds_per_tick;
		note_event.note = event->note_number;
		note_event.pitch_class = pitch_class;
		note_event.is_top = is_top;

		note_events.push_back(note_event);
	}

	return note_events;
}

std::vector<MidiFileAnalyzer::segment_row> MidiFileAnalyzer::build_segment_rows(
    const std::vector<note_on_event>& note_events) const {
	// Sliding windows are based on elapsed seconds, not fixed event counts.
	std::vector<segment_row> rows;
	if (note_events.empty()) {
		return rows;
	}

	std::vector<std::tuple<int, int, int, double>> non_top_windows;
	std::vector<std::tuple<int, int, int, double>> top_windows;

	const double last_event_time = note_events.back().time_seconds;

	for (int start_idx = 0; start_idx < static_cast<int>(note_events.size()); ++start_idx) {
		const double window_start_time = note_events[start_idx].time_seconds;
		const double window_end_limit = window_start_time + sequence_time_window_seconds_;
		if (window_end_limit > last_event_time) {
			break;
		}

		int end_exclusive = start_idx;
		while (end_exclusive < static_cast<int>(note_events.size()) &&
		       note_events[end_exclusive].time_seconds <= window_end_limit) {
			++end_exclusive;
		}

		if (end_exclusive <= start_idx) {
			continue;
		}

		if ((end_exclusive - start_idx) < minimum_window_note_count_) {
			// Sparse windows are optionally extended by one extra window span.
			const double extended_limit = window_end_limit + sequence_time_window_seconds_;
			if (extended_limit <= last_event_time) {
				while (end_exclusive < static_cast<int>(note_events.size()) &&
				       note_events[end_exclusive].time_seconds <= extended_limit) {
					++end_exclusive;
				}
			}
		}

		const int window_length = end_exclusive - start_idx;
		if (window_length <= 0) {
			continue;
		}

		int non_top_count = 0;
		for (int idx = start_idx; idx < end_exclusive; ++idx) {
			if (!note_events[idx].is_top) {
				non_top_count += 1;
			}
		}

		const double non_top_ratio = 100.0 * static_cast<double>(non_top_count) / static_cast<double>(window_length);
		const double top_ratio = 100.0 - non_top_ratio;

		// A window can qualify as non_top, top, or both depending on thresholds.
		if (non_top_ratio >= non_top_7_percentage_) {
			non_top_windows.emplace_back(start_idx, end_exclusive, non_top_count, non_top_ratio);
		}
		if (top_ratio >= top_7_percentage_) {
			top_windows.emplace_back(start_idx, end_exclusive, non_top_count, non_top_ratio);
		}
	}

	append_segment_rows(rows, "non_top", non_top_windows, note_events);
	append_segment_rows(rows, "top", top_windows, note_events);
	return rows;
}

void MidiFileAnalyzer::append_segment_rows	(
    std::vector<segment_row>& rows,
	const std::string& segment_kind,
	const std::vector<std::tuple<int,
	int,
	int,
	double>>& window_stats,
	const std::vector<note_on_event>& note_events) const {
	// Expand qualifying windows into explicit rows, preserving tie variants.
	for (size_t window_idx = 0; window_idx < window_stats.size(); ++window_idx) {
		const int start_idx = std::get<0>(window_stats[window_idx]);
		const int end_exclusive = std::get<1>(window_stats[window_idx]);
		const int non_top_count = std::get<2>(window_stats[window_idx]);
		const double non_top_ratio = std::get<3>(window_stats[window_idx]);

		std::vector<int> window_counts(12, 0);
		for (int idx = start_idx; idx < end_exclusive; ++idx) {
			window_counts[note_events[idx].pitch_class] += 1;
		}

		std::vector<std::vector<int>> window_selected_sets;
		std::vector<std::vector<int>> window_vectors;
		build_top_7_vectors_from_counts(window_counts, window_selected_sets, window_vectors);

		const double start_time = note_events[start_idx].time_seconds;
		const double end_time = note_events[end_exclusive - 1].time_seconds;
		const int window_length_notes = end_exclusive - start_idx;
		const int top_count = window_length_notes - non_top_count;
		const double top_ratio = 100.0 - non_top_ratio;

		const auto scales = detect_scales_from_counts(window_counts);
		const auto& major_match = scales.first;
		const auto& minor_match = scales.second;

		for (size_t variant_idx = 0; variant_idx < window_selected_sets.size(); ++variant_idx) {
			std::vector<std::string> top_notes;
			for (int pitch = 0; pitch < 12; ++pitch) {
				if (std::find(window_selected_sets[variant_idx].begin(), window_selected_sets[variant_idx].end(), pitch) !=
				    window_selected_sets[variant_idx].end()) {
					top_notes.push_back(note_names_[pitch] + "(" + std::to_string(window_counts[pitch]) + ")");
				}
			}

			std::ostringstream top_notes_join;
			for (size_t i = 0; i < top_notes.size(); ++i) {
				if (i > 0) {
					top_notes_join << " | ";
				}
				top_notes_join << top_notes[i];
			}

			segment_row row;
			row.segment_kind = segment_kind;
			row.window_index = static_cast<int>(window_idx) + 1;
			row.variant_index = static_cast<int>(variant_idx) + 1;
			row.start_note_index = start_idx + 1;
			row.end_note_index = end_exclusive;
			row.start_time_seconds = RoundTo(start_time, 6);
			row.end_time_seconds = RoundTo(end_time, 6);
			row.window_length_notes = window_length_notes;

			row.top_note_count = top_count;
			row.non_top_note_count = non_top_count;
			row.top_note_percentage = RoundTo(top_ratio, 3);
			row.non_top_note_percentage = RoundTo(non_top_ratio, 3);

			row.top_note_count_min = top_count;
			row.top_note_count_max = top_count;
			row.non_top_note_count_min = non_top_count;
			row.non_top_note_count_max = non_top_count;
			row.min_top_percentage = row.top_note_percentage;
			row.max_top_percentage = row.top_note_percentage;
			row.min_non_top_percentage = row.non_top_note_percentage;
			row.max_non_top_percentage = row.non_top_note_percentage;

			row.top_7_notes = top_notes_join.str();
			row.top_7_vector = JoinInts(window_vectors[variant_idx], " ");

			row.best_major_scale = major_match.scale_name;
			row.best_major_score = major_match.score;
			row.best_major_confidence = RoundTo(major_match.confidence, 3);

			row.best_harmonic_minor_scale = minor_match.scale_name;
			row.best_harmonic_minor_score = minor_match.score;
			row.best_harmonic_minor_confidence = RoundTo(minor_match.confidence, 3);

			row.min_major_confidence = row.best_major_confidence;
			row.max_major_confidence = row.best_major_confidence;
			row.min_harmonic_minor_confidence = row.best_harmonic_minor_confidence;
			row.max_harmonic_minor_confidence = row.best_harmonic_minor_confidence;

			rows.push_back(row);
		}
	}
}

std::vector<MidiFileAnalyzer::segment_row> MidiFileAnalyzer::combine_segment_rows(
    const std::vector<segment_row>& rows) const {
	if (rows.empty()) {
		return { };
	}

	std::vector<segment_row> sorted_rows = rows;
	// Merge key is (segment kind, tie variant, major label, minor label).
	std::sort(sorted_rows.begin(),
		sorted_rows.end(),
		[](const segment_row& a, const segment_row& b) {
			if (a.segment_kind != b.segment_kind) {
				return a.segment_kind < b.segment_kind;
			}
			if (a.variant_index != b.variant_index) {
				return a.variant_index < b.variant_index;
			}
			if (a.best_major_scale != b.best_major_scale) {
				return a.best_major_scale < b.best_major_scale;
			}
			if (a.best_harmonic_minor_scale != b.best_harmonic_minor_scale) {
				return a.best_harmonic_minor_scale < b.best_harmonic_minor_scale;
			}
			if (a.start_note_index != b.start_note_index) {
				return a.start_note_index < b.start_note_index;
			}
			return a.end_note_index < b.end_note_index;
		});

	std::vector<segment_row> combined;
	segment_row current;
	bool has_current = false;
	std::map<std::string, int> combined_indices;

	for (const auto& row : sorted_rows) {
		const bool same_signature = has_current &&
		    row.segment_kind == current.segment_kind &&
		    row.variant_index == current.variant_index &&
		    row.best_major_scale == current.best_major_scale &&
		    row.best_harmonic_minor_scale == current.best_harmonic_minor_scale;

		const bool touches_current = has_current && row.start_note_index <= (current.end_note_index + 1);

		if (same_signature && touches_current) {
			// Extend current merged range and keep min/max envelope statistics.
			current.end_note_index = std::max(current.end_note_index, row.end_note_index);
			current.end_time_seconds = std::max(current.end_time_seconds, row.end_time_seconds);

			current.top_note_count_min = std::min(current.top_note_count_min, row.top_note_count);
			current.top_note_count_max = std::max(current.top_note_count_max, row.top_note_count);
			current.non_top_note_count_min = std::min(current.non_top_note_count_min, row.non_top_note_count);
			current.non_top_note_count_max = std::max(current.non_top_note_count_max, row.non_top_note_count);

			current.min_top_percentage = std::min(current.min_top_percentage, row.top_note_percentage);
			current.max_top_percentage = std::max(current.max_top_percentage, row.top_note_percentage);
			current.min_non_top_percentage = std::min(current.min_non_top_percentage, row.non_top_note_percentage);
			current.max_non_top_percentage = std::max(current.max_non_top_percentage, row.non_top_note_percentage);

			current.min_major_confidence = std::min(current.min_major_confidence, row.best_major_confidence);
			current.max_major_confidence = std::max(current.max_major_confidence, row.best_major_confidence);
			current.min_harmonic_minor_confidence =
			    std::min(current.min_harmonic_minor_confidence, row.best_harmonic_minor_confidence);
			current.max_harmonic_minor_confidence =
			    std::max(current.max_harmonic_minor_confidence, row.best_harmonic_minor_confidence);

			current.merged_window_count += 1;
			continue;
		}

		if (has_current) {
			combined.push_back(current);
		}

		current = row;
		current.combined_index = ++combined_indices[row.segment_kind];
		current.merged_window_count = 1;
		has_current = true;
	}

	if (has_current) {
		combined.push_back(current);
	}

	return combined;
}

std::vector<MidiFileAnalyzer::segment_row> MidiFileAnalyzer::annotate_dominant_scale_context(
    const std::vector<segment_row>& rows) const {
	if (rows.empty()) {
		return { };
	}

	constexpr double local_context_seconds = 20.0;
	constexpr double low_confidence_threshold = 75.0;
	constexpr double override_majority_ratio = 0.6;
	constexpr double section_bias_ratio = 0.65;
	constexpr double local_override_confidence_threshold = 92.0;

	constexpr double major_min_section_duration_seconds = 20.0;
	constexpr int major_min_section_rows = 5;
	constexpr double major_modulation_min_duration_seconds = 45.0;
	constexpr int major_modulation_min_rows = 10;
	constexpr double major_modulation_confidence_threshold = 85.0;

	constexpr double minor_min_section_duration_seconds = 14.0;
	constexpr int minor_min_section_rows = 4;
	constexpr double minor_modulation_min_duration_seconds = 24.0;
	constexpr int minor_modulation_min_rows = 6;
	constexpr double minor_modulation_confidence_threshold = 80.0;

	// No-clear labels are treated as weak evidence during voting.
	auto is_clear_scale = [](const std::string& scale_name) {
		return !starts_with_no_clear_match(scale_name);
	};

	// Confidence-weighted by segment duration to favor sustained evidence.
	auto vote_weight = [](const segment_row& row, double confidence) {
		const double duration = std::max(row.end_time_seconds - row.start_time_seconds, 0.001);
		return duration * std::max(confidence, 1.0);
	};

	// Decision rule that blends detected scale with local/global context.
	auto choose_filtered_scale = [&](const std::string& detected_scale,
		double detected_confidence,
		const std::string& section_scale,
		double section_ratio,
		const std::string& global_scale) {
		const std::string preferred_scale = is_clear_scale(section_scale) ? section_scale : global_scale;

		if (!is_clear_scale(preferred_scale)) {
			return detected_scale;
		}
		if (!is_clear_scale(detected_scale)) {
			return preferred_scale;
		}
		if (detected_scale == preferred_scale) {
			return detected_scale;
		}
		if (detected_confidence < low_confidence_threshold) {
			return preferred_scale;
		}
		if (section_ratio >= section_bias_ratio) {
			if (detected_confidence >= (local_override_confidence_threshold + 5.0)) {
				return detected_scale;
			}
			return preferred_scale;
		}
		if (section_ratio >= override_majority_ratio &&
		    detected_confidence < (local_override_confidence_threshold + 2.0)) {
			return preferred_scale;
		}
		if (detected_confidence >= local_override_confidence_threshold) {
			return detected_scale;
		}
		return preferred_scale;
	};

	std::vector<segment_row> annotated = rows;
	// Process each segment family independently (top vs non_top).
	std::map<std::string, std::vector<segment_row*>> groups;
	for (auto& row : annotated) {
		groups[row.segment_kind].push_back(&row);
	}

	for (auto& [_, group_rows] : groups) {
		std::sort(group_rows.begin(),
			group_rows.end(),
			[](const segment_row* a, const segment_row* b) {
				if (a->start_time_seconds != b->start_time_seconds) {
					return a->start_time_seconds < b->start_time_seconds;
				}
				if (a->end_time_seconds != b->end_time_seconds) {
					return a->end_time_seconds < b->end_time_seconds;
				}
				return a->variant_index < b->variant_index;
			});

		auto weighted_winner =[&](bool major)->std::optional<std::string> {
			// Global winner over the full group.
			std::map < std::string,
			double > votes ;
			for(const segment_row* row : group_rows) {
			const std::string& scale_name = major ? row->best_major_scale : row->best_harmonic_minor_scale ;
			if(!is_clear_scale(scale_name)) {
			continue ;
		}
		const double confidence = major ? row->max_major_confidence : row->max_harmonic_minor_confidence ;
		votes[scale_name] += vote_weight(*row, confidence) ;
		}

		if(votes.empty()) {
			return std::nullopt ;
		}
		return std::max_element(votes.begin(),
			votes.end(),
			[](const auto& a, const auto& b) {
				return a.second < b.second;
			})->first ;
		};

		auto local_majority =[&](int index, bool major)->std::pair<std::optional<std::string>, double> {
			// Local winner around a row within +/- local_context_seconds.
			const segment_row* center = group_rows[index] ;
			const double start = center->start_time_seconds - local_context_seconds ;
			const double end = center->end_time_seconds + local_context_seconds ;

			std::map < std::string,
			double > votes ;
			for(const segment_row* row : group_rows) {
			if(row->end_time_seconds < start) {
			continue ;
		}
		if(row->start_time_seconds > end) {
			break ;
		}

		const std::string& scale_name = major ? row->best_major_scale : row->best_harmonic_minor_scale ;
		if(!is_clear_scale(scale_name)) {
			continue ;
		}

		const double confidence = major ? row->max_major_confidence : row->max_harmonic_minor_confidence ;
		votes[scale_name] += vote_weight(*row, confidence) ;
		}

		if(votes.empty()) {
			return { std::nullopt, 0.0 } ;
		}

		double total = 0.0 ;
		for(const auto& [__, value] : votes) {
			total += value ;
		}

		auto best = std::max_element(votes.begin(),
			votes.end(),
			[](const auto& a, const auto& b) {
				return a.second < b.second;
			}) ;
			const double ratio = total > 0.0 ? best->second / total : 0.0 ;
			return { best->first, ratio } ;
		};

		const std::string global_major = weighted_winner(true).value_or("No Clear Match (Major)");
		const std::string global_minor = weighted_winner(false).value_or("No Clear Match (Minor)");

		// First pass: attach global/local labels and initial filtered scales.
		for (int i = 0; i < static_cast<int>(group_rows.size()); ++i) {
			segment_row* row = group_rows[i];

			auto[local_major_opt, local_major_ratio] = local_majority(i, true);
			auto[local_minor_opt, local_minor_ratio] = local_majority(i, false);

			row->global_major_scale = global_major;
			row->global_harmonic_minor_scale = global_minor;

			row->section_major_scale = local_major_opt.value_or(global_major);
			row->section_harmonic_minor_scale = local_minor_opt.value_or(global_minor);
			row->section_major_ratio = RoundTo(local_major_ratio, 3);
			row->section_harmonic_minor_ratio = RoundTo(local_minor_ratio, 3);

			row->filtered_major_scale = choose_filtered_scale(
			    row->best_major_scale,
				row->max_major_confidence,
				row->section_major_scale,
				local_major_ratio,
				row->global_major_scale);

			row->filtered_harmonic_minor_scale = choose_filtered_scale(
			    row->best_harmonic_minor_scale,
				row->max_harmonic_minor_confidence,
				row->section_harmonic_minor_scale,
				local_minor_ratio,
				row->global_harmonic_minor_scale);
		}

		// Second pass: smooth short low-confidence runs into nearby stable keys.
		auto smooth_filtered_scale_runs = [&](bool major, double min_duration_seconds, int min_rows) {
			if (group_rows.empty()) {
				return;
			}

			std::vector<std::pair<int, int>> runs;
			int run_start = 0;
			for (int i = 1; i <= static_cast<int>(group_rows.size()); ++i) {
				const bool boundary = i == static_cast<int>(group_rows.size());
				const bool changed = !boundary &&
				    ((major ? group_rows[i]->filtered_major_scale : group_rows[i]->filtered_harmonic_minor_scale) !=
				     (major ? group_rows[run_start]->filtered_major_scale : group_rows[run_start]->filtered_harmonic_minor_scale));
				if (boundary || changed) {
					runs.push_back({ run_start, i - 1 });
					run_start = i;
				}
			}

			for (int run_index = 0; run_index < static_cast<int>(runs.size()); ++run_index) {
				const int start_idx = runs[run_index].first;
				const int end_idx = runs[run_index].second;

				const std::string run_scale = major ? group_rows[start_idx]->filtered_major_scale
				                                    : group_rows[start_idx]->filtered_harmonic_minor_scale;
				if (starts_with_no_clear_match(run_scale)) {
					continue;
				}

				const double run_duration = group_rows[end_idx]->end_time_seconds - group_rows[start_idx]->start_time_seconds;
				const int run_length = end_idx - start_idx + 1;

				double confidence_sum = 0.0;
				for (int i = start_idx; i <= end_idx; ++i) {
					confidence_sum += major ? group_rows[i]->max_major_confidence : group_rows[i]->max_harmonic_minor_confidence;
				}
				const double mean_confidence = confidence_sum / static_cast<double>(run_length);

				const bool is_short_run = run_duration < min_duration_seconds || run_length < min_rows;
				if (!is_short_run || mean_confidence >= local_override_confidence_threshold) {
					continue;
				}

				std::string previous_scale;
				std::string next_scale;

				if (run_index > 0) {
					previous_scale = major ? group_rows[runs[run_index - 1].first]->filtered_major_scale
					                       : group_rows[runs[run_index - 1].first]->filtered_harmonic_minor_scale;
				}
				if (run_index + 1 < static_cast<int>(runs.size())) {
					next_scale = major ? group_rows[runs[run_index + 1].first]->filtered_major_scale
					                   : group_rows[runs[run_index + 1].first]->filtered_harmonic_minor_scale;
				}

				std::string replacement;
				if (!previous_scale.empty() && previous_scale == next_scale) {
					replacement = previous_scale;
				}
				else {
					const std::string global_scale = major ? group_rows[start_idx]->global_major_scale
					                                       : group_rows[start_idx]->global_harmonic_minor_scale;
					if (!starts_with_no_clear_match(global_scale)) {
						replacement = global_scale;
					}
					else if (!previous_scale.empty() && !starts_with_no_clear_match(previous_scale)) {
						replacement = previous_scale;
					}
					else if (!next_scale.empty() && !starts_with_no_clear_match(next_scale)) {
						replacement = next_scale;
					}
				}

				if (replacement.empty() || replacement == run_scale) {
					continue;
				}

				// Apply replacement across the full run.
				for (int i = start_idx; i <= end_idx; ++i) {
					if (major) {
						group_rows[i]->filtered_major_scale = replacement;
					}
					else {
						group_rows[i]->filtered_harmonic_minor_scale = replacement;
					}
				}
			}
		};

		// Third pass: collapse weak modulations back to the dominant scale.
		auto enforce_dominant_sections = [&](bool major,
			double min_duration_seconds,
			int min_rows,
			double min_confidence) {
			const auto dominant_opt =[&]()->std::optional<std::string> {
				std::map < std::string,
				double > votes ;
				for(segment_row* row : group_rows) {
				const std::string& scale = major ? row->filtered_major_scale : row->filtered_harmonic_minor_scale ;
				if(starts_with_no_clear_match(scale)) {
				continue ;
			}
			const double confidence = major ? row->max_major_confidence : row->max_harmonic_minor_confidence ;
			votes[scale] += vote_weight(*row, confidence) ;
			}
			if(votes.empty()) {
				return std::nullopt ;
			}
			return std::max_element(votes.begin(),
				votes.end(),
				[](const auto& a, const auto& b) {
					return a.second < b.second;
				})->first ;
			}();

			if (!dominant_opt.has_value()) {
				return;
			}

			const std::string dominant = dominant_opt.value();
			int run_start = 0;
			for (int i = 1; i <= static_cast<int>(group_rows.size()); ++i) {
				const bool boundary = i == static_cast<int>(group_rows.size());
				const bool changed = !boundary &&
				    ((major ? group_rows[i]->filtered_major_scale : group_rows[i]->filtered_harmonic_minor_scale) !=
				     (major ? group_rows[run_start]->filtered_major_scale : group_rows[run_start]->filtered_harmonic_minor_scale));
				if (!boundary && !changed) {
					continue;
				}

				const std::string run_scale = major ? group_rows[run_start]->filtered_major_scale
				                                    : group_rows[run_start]->filtered_harmonic_minor_scale;
				if (run_scale != dominant && !starts_with_no_clear_match(run_scale)) {
					const int run_end = i - 1;
					const int run_length = run_end - run_start + 1;
					const double run_duration = group_rows[run_end]->end_time_seconds - group_rows[run_start]->start_time_seconds;

					double confidence_sum = 0.0;
					for (int idx = run_start; idx <= run_end; ++idx) {
						confidence_sum += major ? group_rows[idx]->max_major_confidence
						                        : group_rows[idx]->max_harmonic_minor_confidence;
					}
					const double mean_confidence = confidence_sum / static_cast<double>(run_length);

					const bool significant = run_duration >= min_duration_seconds &&
					                         run_length >= min_rows &&
					                         mean_confidence >= min_confidence;
					if (!significant) {
						for (int idx = run_start; idx <= run_end; ++idx) {
							if (major) {
								group_rows[idx]->filtered_major_scale = dominant;
								group_rows[idx]->global_major_scale = dominant;
							}
							else {
								group_rows[idx]->filtered_harmonic_minor_scale = dominant;
								group_rows[idx]->global_harmonic_minor_scale = dominant;
							}
						}
					}
				}

				run_start = i;
			}
		};

		smooth_filtered_scale_runs(true, major_min_section_duration_seconds, major_min_section_rows);
		enforce_dominant_sections(
		    true,
			major_modulation_min_duration_seconds,
			major_modulation_min_rows,
			major_modulation_confidence_threshold);

		smooth_filtered_scale_runs(false, minor_min_section_duration_seconds, minor_min_section_rows);
		enforce_dominant_sections(
		    false,
			minor_modulation_min_duration_seconds,
			minor_modulation_min_rows,
			minor_modulation_confidence_threshold);

		// Final pass: assign monotonic section indices per filtered scale run.
		int major_section_index = 0;
		std::string current_major_scale;
		int minor_section_index = 0;
		std::string current_minor_scale;

		for (segment_row* row : group_rows) {
			if (row->filtered_major_scale != current_major_scale) {
				current_major_scale = row->filtered_major_scale;
				major_section_index += 1;
			}
			row->filtered_major_scale_section_index = major_section_index;

			if (row->filtered_harmonic_minor_scale != current_minor_scale) {
				current_minor_scale = row->filtered_harmonic_minor_scale;
				minor_section_index += 1;
			}
			row->filtered_harmonic_minor_scale_section_index = minor_section_index;
		}
	}

	return annotated;
}

std::vector<MidiFileAnalyzer::scale_section> MidiFileAnalyzer::build_scale_sections(
    const std::vector<segment_row>& rows,
	bool major_family) const {
	// Sections are contiguous runs grouped by (segment kind, section index, scale).
	std::vector<segment_row> sorted = rows;
	std::sort(sorted.begin(),
		sorted.end(),
		[&](const segment_row& a, const segment_row& b) {
			if (a.segment_kind != b.segment_kind) {
				return a.segment_kind < b.segment_kind;
			}

			const int a_section = major_family ? a.filtered_major_scale_section_index
			                                   : a.filtered_harmonic_minor_scale_section_index;
			const int b_section = major_family ? b.filtered_major_scale_section_index
			                                   : b.filtered_harmonic_minor_scale_section_index;

			if (a_section != b_section) {
				return a_section < b_section;
			}
			if (a.start_time_seconds != b.start_time_seconds) {
				return a.start_time_seconds < b.start_time_seconds;
			}
			return a.end_time_seconds < b.end_time_seconds;
		});

	std::vector<scale_section> sections;

	struct CurrentSection {
		std::string signature;
		std::string segment_kind;
		int section_index = 0;
		std::string scale;
		double start_time_seconds = 0.0;
		double end_time_seconds = 0.0;
		double confidence_sum = 0.0;
		int confidence_count = 0;
	};

	std::optional<CurrentSection> current;

	for (const auto& row : sorted) {
		const int section_index = major_family ? row.filtered_major_scale_section_index
		                                       : row.filtered_harmonic_minor_scale_section_index;
		const std::string& scale = major_family ? row.filtered_major_scale : row.filtered_harmonic_minor_scale;
		const double confidence = major_family ? row.max_major_confidence : row.max_harmonic_minor_confidence;

		const std::string signature = row.segment_kind + "|" + std::to_string(section_index) + "|" + scale;
		const bool can_merge = current.has_value() && current->signature == signature &&
		                       row.start_time_seconds <= (current->end_time_seconds + 0.001);

		if (can_merge) {
			// Extend active section and aggregate confidence for mean reporting.
			current->end_time_seconds = std::max(current->end_time_seconds, row.end_time_seconds);
			current->confidence_sum += confidence;
			current->confidence_count += 1;
			continue;
		}

		if (current.has_value()) {
			// Flush completed section before starting a new one.
			scale_section section;
			section.scale_family = major_family ? "major" : "minor";
			section.segment_kind = current->segment_kind;
			section.section_index = current->section_index;
			section.scale = current->scale;
			section.confidence = RoundTo(current->confidence_sum / static_cast<double>(current->confidence_count), 1);
			section.start_time_seconds = current->start_time_seconds;
			section.end_time_seconds = current->end_time_seconds;
			sections.push_back(section);
		}

		CurrentSection next;
		next.signature = signature;
		next.segment_kind = row.segment_kind;
		next.section_index = section_index;
		next.scale = scale;
		next.start_time_seconds = row.start_time_seconds;
		next.end_time_seconds = row.end_time_seconds;
		next.confidence_sum = confidence;
		next.confidence_count = 1;
		current = next;
	}

	if (current.has_value()) {
		// Flush tail section.
		scale_section section;
		section.scale_family = major_family ? "major" : "minor";
		section.segment_kind = current->segment_kind;
		section.section_index = current->section_index;
		section.scale = current->scale;
		section.confidence = RoundTo(current->confidence_sum / static_cast<double>(current->confidence_count), 1);
		section.start_time_seconds = current->start_time_seconds;
		section.end_time_seconds = current->end_time_seconds;
		sections.push_back(section);
	}

	return sections;
}

