/**
*	@file		MidiFileAnalyzer.h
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

#pragma once

#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

#include "midiFileEvent.h"
#include "../LibAPI/types.h"



// Analyzer state and outputs are intentionally stored on the class so callers
// can run analyze() once and then query multiple result views.
class MidiFileAnalyzer {
public:
	// Normalized note timeline used by the segmentation stage.
	struct note_on_event {
		double time_seconds = 0.0;
		int note = 0;
		int pitch_class = 0;
		bool is_top = false;
	};

	// Score details for one scale family (major or harmonic minor).
	struct scale_match {
		std::string scale_type;
		int root_index = 0;
		std::string scale_name;
		double score = 0.0;
		double confidence = 0.0;
		double off_scale_ratio = 0.0;
		bool rejected_by_threshold = false;
	};

	// Per-window and merged-row analysis output. Some fields are only meaningful
	// after the combine/annotation passes complete.
	struct segment_row {
		std::string segment_kind;
		int window_index = 0;
		int combined_index = 0;
		int variant_index = 0;
		int start_note_index = 0;
		int end_note_index = 0;
		double start_time_seconds = 0.0;
		double end_time_seconds = 0.0;
		int window_length_notes = 0;
		int merged_window_count = 1;

		int top_note_count = 0;
		int non_top_note_count = 0;
		double top_note_percentage = 0.0;
		double non_top_note_percentage = 0.0;

		int top_note_count_min = 0;
		int top_note_count_max = 0;
		int non_top_note_count_min = 0;
		int non_top_note_count_max = 0;
		double min_top_percentage = 0.0;
		double max_top_percentage = 0.0;
		double min_non_top_percentage = 0.0;
		double max_non_top_percentage = 0.0;

		std::string top_7_notes;
		std::string top_7_vector;

		std::string best_major_scale;
		std::string best_harmonic_minor_scale;
		double best_major_score = 0.0;
		double best_harmonic_minor_score = 0.0;
		double best_major_confidence = 0.0;
		double best_harmonic_minor_confidence = 0.0;

		double min_major_confidence = 0.0;
		double max_major_confidence = 0.0;
		double min_harmonic_minor_confidence = 0.0;
		double max_harmonic_minor_confidence = 0.0;

		std::string global_major_scale;
		std::string global_harmonic_minor_scale;
		std::string section_major_scale;
		std::string section_harmonic_minor_scale;
		double section_major_ratio = 0.0;
		double section_harmonic_minor_ratio = 0.0;

		std::string filtered_major_scale;
		std::string filtered_harmonic_minor_scale;
		int filtered_major_scale_section_index = 0;
		int filtered_harmonic_minor_scale_section_index = 0;
	};

	// Final, contiguous section output used by API consumers.
	struct scale_section {
		std::string scale_family;
		std::string segment_kind;
		int section_index = 0;
		std::string scale;
		double confidence = 0.0;
		double start_time_seconds = 0.0;
		double end_time_seconds = 0.0;
	};

	MidiFileAnalyzer(
	    double non_top_7_percentage = 60.0,
		double top_7_percentage = 60.0,
		double sequence_time_window_seconds = 5.0,
		int minimum_window_note_count = 20,
		double off_scale_penalty_weight = 1.0,
		double adaptive_penalty_strength = 3.0,
		double nonlinear_penalty_power = 0.5,
		double off_scale_reject_threshold = 0.15,
		double missing_note_penalty_weight = 1.5);

	// Main analysis entry point.
	// events: all MIDI events grouped by tracks.
	// tic_per_beat: PPQ resolution used for tick-to-seconds conversion.
	// bpm: tempo used for tick-to-seconds conversion.
	void analyze(std::vector<std::vector<MidiFileEvent>> events, int tic_per_beat, double bpm);
	
	// Sort the segments by start time, then end time, then segment kind, then variant index.
	void process_scale_sections();
	
	std::vector<simple_scale_segment_t> get_simple_scale_segments();

	// Accessors for analysis outputs.
	const std::vector<int>& note_counts() const;
	const std::vector<int>& channel_note_counts() const;
	const std::vector<std::vector<int>>& vectors() const;
	const std::vector<note_on_event>& note_on_events() const;
	const std::vector<segment_row>& combined_segment_rows() const;
	const std::vector<scale_section>& major_segments() const;
	const std::vector<scale_section>& minor_segments() const;
	
	std::vector<simple_scale_segment_t> simple_scale_segments = {};

private:
	// Keep note-on semantics aligned with the Python implementation:
	// event_command == 0x90, velocity > 0, and exclude channel 10 percussion.
	bool is_note_on_for_analysis(const MidiFileEvent& event) const;

	// Validate constructor tuning knobs before each run.
	void validate_parameters() const;

	// Build top-7 pitch-class selections from counts.
	// selected_sets contains pitch-class indices per variant.
	// vectors_out contains 12-length binary vectors for those variants.
	void build_top_7_vectors_from_counts(
	    const std::vector<int>& counts,
		std::vector<std::vector<int>>& selected_sets,
		std::vector<std::vector<int>>& vectors_out) const;

	// Evaluate one scale family template across all 12 roots.
	scale_match best_scale_match(
	    const std::vector<double>& template_weights,
		const std::string& scale_label,
		const std::vector<int>& counts) const;

	// Compute both major and harmonic minor matches for a pitch profile.
	std::pair<scale_match, scale_match> detect_scales_from_counts(const std::vector<int>& counts) const;

	// Flatten track events into a single chronological note-on timeline.
	std::vector<note_on_event> build_note_on_events(
	    const std::vector<std::vector<MidiFileEvent>>& events,
		int tic_per_beat,
		double bpm) const;

	// Sliding-window segmentation stage.
	std::vector<segment_row> build_segment_rows(const std::vector<note_on_event>& note_events) const;

	// Expand qualifying windows into detailed rows, preserving tie variants.
	void append_segment_rows(
	    std::vector<segment_row>& rows,
		const std::string& segment_kind,
		const std::vector<std::tuple<int,
		int,
		int,
		double>>& window_stats,
		const std::vector<note_on_event>& note_events) const;

	// Merge touching windows with equal scale signatures.
	std::vector<segment_row> combine_segment_rows(const std::vector<segment_row>& rows) const;

	// Add global/local context labels and apply smoothing heuristics.
	std::vector<segment_row> annotate_dominant_scale_context(const std::vector<segment_row>& rows) const;

	// Collapse annotated rows into contiguous output sections.
	std::vector<scale_section> build_scale_sections(
	    const std::vector<segment_row>& rows,
		bool major_family) const;

	// Note names are pitch-class labels [0..11].
	std::vector<std::string> note_names_;

	// User-tunable thresholds and weights copied from constructor arguments.
	double non_top_7_percentage_;
	double top_7_percentage_;
	double sequence_time_window_seconds_;
	int minimum_window_note_count_;
	double off_scale_penalty_weight_;
	double adaptive_penalty_strength_;
	double nonlinear_penalty_power_;
	double off_scale_reject_threshold_;
	double missing_note_penalty_weight_;

	// Analysis outputs and scratch state populated during analyze().
	std::vector<int> note_counts_;
	std::vector<int> channel_note_counts_;
	std::vector<std::vector<int>> selected_sets_;
	std::vector<std::vector<int>> vectors_;
	std::vector<bool> top_pitch_classes_for_timeline_;
	std::vector<note_on_event> note_on_events_;
	std::vector<segment_row> combined_segment_rows_;
	std::vector<scale_section> major_segments_;
	std::vector<scale_section> minor_segments_;
};

