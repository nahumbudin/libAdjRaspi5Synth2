/**
*	@file		midiFileAnalyzer.h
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

#include <string>
#include <list>
#include <vector>
#include <set>
#include <any>
#include <unordered_map>
#include <map>
#include <optional>

#include "midiFileEvent.h"


// Lightweight event used by the analysis stage.
typedef struct analyzer_note
{
	double time; // Time in seconds
	int note_number; // MIDI note number (0-127)
	int pitch_class; // Pitch class (0-11 C C# D D# E F F# G G# A A# B)
	bool is_top; // true if the note is one of the top 7 notes in the current time window, false otherwise
} analyzer_note_t;

// Result of matching a pitch-class histogram against a scale template.
typedef struct scale_match_result
{
	std::string scale_type; // Name of the scale type (e.g., "Major", "Minor", etc.)
	int root_index; // Index of the root note in the scale template (0-11)
	std::string scale_name; // Name of the scale (e.g., "C Major", "A Minor", etc.)
	double score; // Matching score (higher is better)
	double confidence; // Confidence level of the match (0.0 to 1.0)
	double of_scale_ratio; // Ratio of notes that are in the scale (0.0 to 1.0)
	bool rejected_by_threshold; // true if the match was rejected due to low score or confidence		
} scale_match_result_t;

struct SegmentRow {
	std::string segment_kind;
	int variant_index;
	std::string best_major_scale;
	std::string best_harmonic_minor_scale;
	int start_note_index;
	int end_note_index;
};


class MidiFileAnalyzer
{
public:
	MidiFileAnalyzer();
	~MidiFileAnalyzer() = default;
	
	void analyze(std::vector<std::vector<MidiFileEvent>> events, int tic_per_beat = 480, double bpm = 120.0);
	
	
	
private:
	int init();
	
	
	
	void parse();
	void analyze_scales_and_modulations();
	
	bool is_note_on_for_analysis(MidiFileEvent event);
	int get_pitch_class(MidiFileEvent event);
	std::vector<analyzer_note_t> build_note_on_events(std::vector<std::vector<MidiFileEvent>> events);
	
	std::pair<std::vector<std::set<int>>, std::vector<std::vector<int>>> 
		build_top_7_vectors_from_counts(const std::vector<int>& counts);
	
	std::vector<std::unordered_map<std::string, std::any>> build_segments_rows(const std::vector<analyzer_note_t>& note_on_evnts);
	
	std::vector<std::unordered_map<std::string, std::any>>
		make_window_rows(int start_idx, int end_idx, std::vector<analyzer_note_t> window_events, 
							int non_top_count, double non_top_ratio, std::string segment_kind);
	
	std::string join_vector_to_string(const std::vector<int>& vec);
	
	
	std::map<std::string, scale_match_result_t> detect_scales_from_counts(std::vector<int> counts);
	
	std::vector<std::unordered_map<std::string, std::any>> combine_segments_rows(std::vector<std::unordered_map<std::string, std::any>> segments_rows);
	
	std::vector<std::unordered_map<std::string, std::any>>  annotate_dominant_scale_context(std::vector<std::unordered_map<std::string, std::any>> segments_rows);
	
	std::optional<std::string> weighted_winner(
    const std::vector<std::unordered_map<std::string,
		std::any>>& rows,
		const std::string& scaleKey,
		const std::string& confidenceKey);
	
	bool is_clear_scale(const std::string& scale_name);
	
	double vote_weight(const std::unordered_map<std::string, std::any>& row, const std::string& confidence_key);
	
	std::pair<std::optional<std::string>, double> local_majority(
    const std::vector<std::unordered_map<std::string,
		std::any>>& rows,
		size_t row_index,
		const std::string& scale_key,
		const std::string& confidence_key,
		double context_window);
	
	std::string choose_filtered_scale(
		const std::string& detected_scale,
		double detected_confidence,
		const std::string& section_scale,
		double section_ratio,
		const std::string& global_scale);
	
	//const std::vector<std::string> scale_types = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
	
	const std::vector<std::string> notes_names = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
	
	double non_top7_percentage;
	double top7_percentage;
	double sequence_time_window; // Time window for analyzing sequences of notes (in seconds)
	int minimum_window_note_count; // Minimum number of notes in a time window to consider it for analysis
	double off_scale_penalty_weight; // Weight for penalizing scales that are offset from the detected root note
	double adaptive_penalty_strength; // Strength of the adaptive penalty for scales that are offset from the detected root note.
	double non_linear_penalty_power; // Power for the non-linear penalty function (e.g., 2.0 for quadratic penalty)
	double off_scale_rejected_threshold; // Threshold for rejecting scales based on the ratio of off-scale notes
	double missing_notes_penalty_weight; // Weight for penalizing scales that are missing notes from the detected root note
	double local_context_seconds; // Time window for analyzing local context (in seconds)
	double low_confidence_level; // Confidence level below which a scale match is considered low confidence
	double override_majority_ratio; // Ratio of low confidence matches that can be overridden by the majority of high confidence matches
	double section_bias_ratio; // Ratio of low confidence matches that can be overridden by the majority of high confidence matches
	double local_override_confidence_threshold; // Confidence level below which a local override can be applied
	double major_min_section_duration_seconds; // Minimum duration of a section in seconds for major/minor scale analysis
	double major_min_section_rows; // Minimum number of rows - alternative results in section
	double major_modulation_min_duration_seconds; // Minimum duration of a section in seconds for major/minor scale analysis
	double major_modilation_min_section_rows; // Minimum number of rows - alternative results in section
	double major_modulation_confidence_threshold; // Minimum confidence level for a modulation to be considered valid
	double minor_min_section_duration_seconds; // Minimum duration of a section in seconds for major/minor scale analysis
	double minor_min_section_rows; // Minimum number of rows - alternative results in section
	double minor_modulation_min_duration_seconds; // Minimum duration of a section in seconds for major/minor scale analysis
	double minor_modilation_min_section_rows; // Minimum number of rows - alternative results in section
	double minor_modulation_confidence_threshold; // Minimum confidence level for a modulation to be considered valid
	
	double seconds_to_ticks = 1.0; // Conversion factor from seconds to ticks (to be set based on MIDI file tempo and resolution)
	
	std::vector<int> note_counts = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}; // Count of notes for each pitch class (0-11)
	std::vector<int> channel_note_counts = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }; // Count of notes for each MIDI channel (0-15)
	
	std::vector<std::set<int>> selected_sets = {}; 
	std::vector<std::vector<int>> vectors = { };
	std::set<int> top_pitch_classes_for_timeline = { };
	std::vector<analyzer_note_t> note_on_events = {};
	std::vector<std::unordered_map<std::string, std::any>> combined_segments_rows = { };
	std::vector<std::unordered_map<std::string, std::any>> major_segments = {};
	std::vector<std::unordered_map<std::string, std::any>> minor_segments = {};
	std::vector<std::unordered_map<std::string, std::any>> dominant_segments = { };
	std::vector<std::unordered_map<std::string, std::any>> simple_segments = {};
	
	
	
	
	
	
};

