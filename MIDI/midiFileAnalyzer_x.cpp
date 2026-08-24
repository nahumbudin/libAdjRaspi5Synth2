/**
*	@file		midiFileAnalyzer.cpp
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

#include <algorithm> // For std::sort, std::min
#include <cmath>
#include <sstream>
#include <numeric> // Required for std::accumulate
#include <functional> // For std::greater
#include <numeric>   // For std::inner_product
#include <tuple>     // For std::tie
#include <utility>    // For std::pair

#include "../utils/utils.h"
#include "midiFileAnalyzer.h"


MidiFileAnalyzer::MidiFileAnalyzer()
{
	// Constructor implementation
	init();
}

int MidiFileAnalyzer::init()
{
	non_top7_percentage = 60.0;
	top7_percentage = 60.0;
	sequence_time_window = 5.0;
	minimum_window_note_count = 20;
	off_scale_penalty_weight = 1.0;
	adaptive_penalty_strength = 3.0;
	non_linear_penalty_power = 0.5;
	off_scale_rejected_threshold = 0.15;
	missing_notes_penalty_weight = 1.5;
	local_context_seconds = 20.0;
	low_confidence_level = 75.0;
	override_majority_ratio = 0.6;
	section_bias_ratio = 0.65;
	local_override_confidence_threshold = 92.0; 
	major_min_section_duration_seconds = 20; 
	major_min_section_rows = 5; 
	major_modulation_min_duration_seconds = 45; 
	major_modilation_min_section_rows = 10; 
	major_modulation_confidence_threshold = 85.0; 
	minor_min_section_duration_seconds = 14.0; 
	minor_min_section_rows = 4; 
	minor_modulation_min_duration_seconds = 24.0; 
	minor_modilation_min_section_rows = 6; 
	minor_modulation_confidence_threshold = 80.0; 
	
	seconds_to_ticks = 1.0; // Conversion factor from seconds to ticks (to be set based on MIDI file tempo and resolution)
	
	return 0;
}


/** Analyze the MIDI events */
 void MidiFileAnalyzer::analyze(std::vector<std::vector<MidiFileEvent>> events, int tic_per_beat, double bpm)
{
	seconds_to_ticks = (tic_per_beat * 60.0) / bpm;
	
	// Count the number of notes in each pitch class (0-11) and channels (0-15) for the entire MIDI file
	for (const auto& track_events : events) {
		for (const auto& event : track_events) {
			if (is_note_on_for_analysis(event)) {
				int pitch_class = get_pitch_class(event);
				note_counts[pitch_class]++;
				channel_note_counts[event.channel]++;
			}
		}
	}
	
	auto[ selected, vectors_list ] = build_top_7_vectors_from_counts(note_counts);
	selected_sets = selected;
	vectors = vectors_list;
	
	top_pitch_classes_for_timeline.clear();
	// Flattening step: loop through every set, then loop through every integer
	for (const auto& inner_set : selected_sets) {
		for (int pitch_class : inner_set) {
			top_pitch_classes_for_timeline.insert(pitch_class); // Inserts and ignores duplicates
		}
	}
	
	// startTime is raw MIDI ticks; 
	note_on_events = build_note_on_events(events);
	
	// Segments rows - representing the detected scales and modulations over time sevtions (rows in csv file)
	std::vector<std::unordered_map<std::string, std::any>> segments_rows = build_segments_rows(note_on_events);

	combined_segments_rows = combine_segments_rows(segments_rows);
	
	// Create a working variable or sort the vector directly in-place
	std::sort(combined_segments_rows.begin(),
		combined_segments_rows.end(),
		[](const auto& a, const auto& b) {
			return std::forward_as_tuple(
			    std::any_cast<double>(a.at("start_time_seconds")),
				std::any_cast<double>(a.at("end_time_seconds")),
				std::any_cast<std::string>(a.at("segment_kind")),
				std::any_cast<int>(a.at("variant_index"))) < std::forward_as_tuple(
			    std::any_cast<double>(b.at("start_time_seconds")),
				std::any_cast<double>(b.at("end_time_seconds")),
				std::any_cast<std::string>(b.at("segment_kind")),
				std::any_cast<int>(b.at("variant_index")));
		});
	
	combined_segments_rows = annotate_dominant_scale_context(combined_segments_rows);

	// = analyze_scales_and_modulations(note_on_events, seconds_to_ticks);
	
	return;
}

/** Check if the event is midi-on event with velocity > 0 and not a drum channel (channel 9) */
bool MidiFileAnalyzer::is_note_on_for_analysis(MidiFileEvent event)
{
	return event.event_command == 0x90 && event.velocity > 0 && event.channel != 9;
}

/** Get the pitch class (0-11 regardless of octave) of a MIDI note event */
int MidiFileAnalyzer::get_pitch_class(MidiFileEvent event)
{
	return event.note_number % 12;
}

/** Build note-on (for analysis)  events from MIDI events */
std::vector<analyzer_note_t> MidiFileAnalyzer::build_note_on_events(std::vector<std::vector<MidiFileEvent>> events)
{
	std::vector<analyzer_note_t> notes_events;
	
	// Optimize performance by reserving memory upfront
	notes_events.reserve(events.size());
	
	for (const auto& track_events : events) {
		for (const auto& event : track_events) {
			// filter note-on events with velocity > 0 and not a drum channel (channel 9)
			if (is_note_on_for_analysis(event)) {
				int pitch_class = get_pitch_class(event);
            
				// Mark if the pitch is one of the 7 most used pitch classes for the timeline
				bool isTop = top_pitch_classes_for_timeline.count(pitch_class) > 0; 
				
				notes_events.push_back(analyzer_note_t {
					static_cast<double>(event.start_time),
					// time
					static_cast<int>(event.note_number),
					pitch_class,
					isTop                                 
				});
			}
		}
	}	
	
	return notes_events;
}

/** Build top 7 notes vectors from counts (might be more than 1 if there are ties) */
std::pair<std::vector<std::set<int>>, std::vector<std::vector<int>>> 
		MidiFileAnalyzer::build_top_7_vectors_from_counts(const std::vector<int>& counts)
{
	// 1. Sort a copy descending to find the 7th element
	std::vector<int> sorted_counts = counts;
	std::sort(sorted_counts.begin(), sorted_counts.end(), std::greater<int>());
    
	// Safety check: ensure counts array has at least 7 elements
	int seventh_count = (sorted_counts.size() >= 7) ? sorted_counts[6] : 0;

	// 2. Filter indices based on comparison to seventh_count
	std::vector<int> above_indices;
	std::vector<int> equal_indices;
	for (int i = 0; i < static_cast<int>(counts.size()); ++i) {
		if (counts[i] > seventh_count) {
			above_indices.push_back(i);
		}
		else if (counts[i] == seventh_count) {
			equal_indices.push_back(i);
		}
	}

	// Calculate how many more indices we need from equal_indices to reach 7 notes
	int needs_from_equal = 7 - static_cast<int>(above_indices.size());
	std::vector<std::set<int>> selected_sets;

	// 3. Logic to determine selected sets
	if (needs_from_equal <= 0 || static_cast<int>(equal_indices.size()) <= needs_from_equal) {
		// Only one set is needed: above_indices + all equal_indices
		std::set<int> combined(above_indices.begin(), above_indices.end());
		int take_count = std::max(0, needs_from_equal);
        
		// Take first N from equal_indices
		for (int i = 0; i < take_count && i < static_cast<int>(equal_indices.size()); ++i) {
			combined.insert(equal_indices[i]);
		}
		selected_sets.push_back(combined);
	}
	else {
		// Selected A: above + take first N from equal
		std::set<int> selected_A(above_indices.begin(), above_indices.end());
		for (int i = 0; i < needs_from_equal; ++i) {
			selected_A.insert(equal_indices[i]);
		}

		// Selected B: above + take last N from equal (Kotlin: takeLast)
		std::set<int> selected_B(above_indices.begin(), above_indices.end());
		int startIdx = static_cast<int>(equal_indices.size()) - needs_from_equal;
		for (size_t i = startIdx; i < equal_indices.size(); ++i) {
			selected_B.insert(equal_indices[i]);
		}

		selected_sets.push_back(selected_A);
		// C++ std::set comparison handles element-by-element equality out of the box
		if (selected_A != selected_B) {
			selected_sets.push_back(selected_B);
		}
	}

	// 4. Map sets to 12-dimensional binary indicator vectors
	std::vector<std::vector<int>> vectors;
	vectors.reserve(selected_sets.size());

	for (const auto& selected : selected_sets) {
		std::vector<int> vec(12, 0); // Initialize a vector of size 12 with 0s
		for (int i = 0; i < 12; ++i) {
			if (selected.count(i) > 0) {
				vec[i] = 1; // Not count?
			}
		}
		vectors.push_back(vec);
	}

	// 5. Return as a pair 
	return std::make_pair(selected_sets, vectors);	
}

/** Search for sections (rows) where a scale is detected */
std::vector<std::unordered_map<std::string, std::any>> 
	MidiFileAnalyzer::build_segments_rows(const std::vector<analyzer_note_t>& note_on_evnts)
{
	std::vector<std::unordered_map<std::string, std::any>> rows = { };
	double last_events_time = note_on_evnts.back().time;
	
	// Fresh window per start index (Python style)
	size_t start_index = 0;
	for (start_index = 0; start_index < note_on_evnts.size(); ++start_index) 
	{
		analyzer_note_t start_event = note_on_evnts[start_index];
		double window_start_time = start_event.time;
		double window_end_limit = window_start_time + sequence_time_window * seconds_to_ticks; // "5" seconds window
		if (window_end_limit > last_events_time) 
		{
			// End of events reached, no more windows can be formed
			break;
		}
		
		// go to the last event within the time window
		int end_index_exclusive = start_index;
		while (end_index_exclusive < static_cast<int>(note_on_evnts.size()) && note_on_evnts[end_index_exclusive].time <= window_end_limit) 
		{
			end_index_exclusive++;
		}
		
		// Check if empty
		if (start_index >= end_index_exclusive)
		{
			// No events in the window
			continue;
		}
		
		// Calculate the size using indices (equivalent to window.size)
		size_t window_size = end_index_exclusive - start_index;
		
		if (window_size < minimum_window_note_count) {
			// Not enough notes in the window - extend the window size.
			double extended_limit = window_end_limit + sequence_time_window * seconds_to_ticks;
    
			if (extended_limit <= last_events_time) {
				// Expand the exclusive index forward based on the time limit
				while (end_index_exclusive < note_on_evnts.size() && note_on_evnts[end_index_exclusive].time <= extended_limit) {
					end_index_exclusive += 1;
				}
        
				window_size = end_index_exclusive - start_index;
			}
		}
		
		// Create the concrete vector subset from the finalized index range
		std::vector<analyzer_note_t> window(note_on_evnts.begin() + start_index, note_on_evnts.begin() + end_index_exclusive);
		
		// Count how many events in the current window do NOT have .is_top set to true
		size_t non_top_count = std::count_if(
		    window.begin(), 
			window.end(), 
			[](const analyzer_note_t& it) { 
				return !it.is_top; 
			});
		
		double non_top_ratio = 100.0 * non_top_count / static_cast<double>(window.size());
		double top_ratio = 100.0 - non_top_ratio;
		
		// Build a segments of the non top 7 notes domination, if the ratio of non-top notes exceeds the threshold
		if (non_top_ratio >= non_top7_percentage) {
			// Generate the window rows
			auto window_rows = make_window_rows(
			    start_index,
				end_index_exclusive,
				window,
				non_top_count,
				non_top_ratio,
				"non_top");

			// Efficiently append (addAll) the elements to the main rows vector
			rows.insert(
			    rows.end(),
				std::make_move_iterator(window_rows.begin()),
				std::make_move_iterator(window_rows.end()));
		}
		
		// Build a segments of the top 7 notes domination, if the ratio of top notes exceeds the threshold
		if (top_ratio >= top7_percentage) {
			// Generate the window rows for the "top" category
			auto window_rows = make_window_rows(
			    start_index,
				end_index_exclusive,
				window,
				non_top_count, // Keeping non_top_count to match your Kotlin logic
				non_top_ratio, // Keeping non_top_ratio to match your Kotlin logic
				"top");

			// Efficiently append (addAll) the elements to the main rows vector
			rows.insert(
			    rows.end(),
				std::make_move_iterator(window_rows.begin()),
				std::make_move_iterator(window_rows.end()));
		}
		
		
		// Move the start index to the last event of the current window for the next iteration
		start_index = end_index_exclusive - 1; 
	}
	
	return rows;
}

std::vector<std::unordered_map<std::string, std::any>>
		MidiFileAnalyzer::make_window_rows(int start_idx,
	int end_idx,
	std::vector<analyzer_note_t> window_events, 
	int non_top_count,
	double non_top_ratio,
	std::string segment_kind)
{
	// Build the window notes histogram.
	std::vector<int> pitch_class_counts(12, 0);
	for (const auto& note : window_events) {
		pitch_class_counts[note.pitch_class]++;
	}
	
	// Analyze the window
	auto[select_sets, vectors_list] = build_top_7_vectors_from_counts(pitch_class_counts);
	std::vector<std::set<int>> selected_sets = select_sets;
	std::vector<std::vector<int>> vectors = vectors_list;
	
	
	double start_time_raw = window_events.front().time;
	double end_time_raw = window_events.back().time;
	double start_time_seconds = (seconds_to_ticks > 0) ? start_time_raw / seconds_to_ticks : 0.0;
	double end_time_seconds = (seconds_to_ticks > 0) ? end_time_raw / seconds_to_ticks : 0.0;
	
	int window_length = window_events.size();
	int top_count = window_length - non_top_count;
	double top_ratio = 100.0 - non_top_ratio;	
	
	std::vector<std::unordered_map<std::string, std::any>> rows;
	
	size_t variant_index = 0;
	for (const auto& selected : selected_sets)
	{
		// Filter 0..11 and join to string:
		std::ostringstream ss;
		bool is_first = true;
		
		for (int it = 0; it < 12; it++)
		{
			// .filter { selected.contains(it) }
			// Assumes selected is a container like std::set, std::vector, or std::unordered_set
			if (selected.find(it) != selected.end()) 
			{ 
				// Handle the " | " delimiter separation cleanly
				if (!is_first) {
					ss << " | ";
				}
				
				is_first = false;
				
				// Append string values: noteNames[it](windowCounts[it])
				ss << notes_names[it] << "(" << pitch_class_counts[it] << ")";
			}
		}
		
		std::string top_notes_str = ss.str();
		
		//Detect scales and safely cast the map variants
		auto scale_matches = detect_scales_from_counts(pitch_class_counts);
		
		// Equivalent to "as ScaleMatch" using std::any_cast
		scale_match_result_t major_match = std::any_cast<scale_match_result_t>(scale_matches["major"]);
		scale_match_result_t minor_match = std::any_cast<scale_match_result_t>(scale_matches["harmonic_minor"]);
		
		std::unordered_map<std::string, std::any> new_row;
		
		new_row["segment_kind"]                   = segment_kind;
		new_row["window_index"]                   = 1;
		new_row["variant_index"]                  = static_cast<int>(variant_index + 1);
		new_row["start_note_index"]               = static_cast<int>(start_idx + 1);
		new_row["end_note_index"]                 = static_cast<int>(end_idx);
		new_row["start_time_seconds"]             = Utils::round_to_one(start_time_seconds);
		new_row["end_time_seconds"]               = Utils::round_to_one(end_time_seconds);
		new_row["window_length_notes"]            = window_length;
		new_row["top_note_count"]                 = top_count;
		new_row["top_note_percentage"]            = Utils::round_to_three(top_ratio);
		new_row["non_top_note_count"]             = non_top_count;
		new_row["non_top_note_percentage"]        = Utils::round_to_three(non_top_ratio);
		new_row["top_7_notes"]                    = top_notes_str;
		new_row["top_7_vector"]                   = join_vector_to_string(vectors[variant_index]);
		new_row["best_major_scale"]               = major_match.scale_name;
		new_row["best_major_score"]               = major_match.score;
		new_row["best_major_confidence"]          = Utils::round_to_three(major_match.confidence);
		new_row["best_harmonic_minor_scale"]      = minor_match.scale_name;
		new_row["best_harmonic_minor_score"]      = minor_match.score;
		new_row["best_harmonic_minor_confidence"] = Utils::round_to_three(minor_match.confidence);
		new_row["max_major_confidence"]           = Utils::round_to_three(major_match.confidence);
		new_row["max_harmonic_minor_confidence"]  = Utils::round_to_three(minor_match.confidence);
		
		// Add the unordered map row to your main rows collection
		// (Using std::move avoids copying the map data in memory)
		rows.push_back(std::move(new_row));

		// Manual increment for variantIdx at the bottom of the loop body
		variant_index++;
		
	}
	
	return rows;
}

// Helper function to join a vector of integers into a string representation
std::string MidiFileAnalyzer::join_vector_to_string(const std::vector<int>& vec)
{
	std::ostringstream ss;
	for (size_t i = 0; i < vec.size(); ++i) {
		if (i > 0) ss << " ";
		ss << vec[i];
	}
	
	return ss.str();
}

std::map<std::string, scale_match_result_t> MidiFileAnalyzer::detect_scales_from_counts(std::vector<int> counts)
{
	// Weights for the major and minor scale templates, representing the importance of each pitch class in the scale.
	std::vector<double> major_template = {5.0, 0.0, 2.0, 0.0, 3.5, 2.0, 0.0, 4.0, 0.0, 2.0, 0.0, 2.0};
    std::vector<double> minor_template = {5.0, 0.0, 2.0, 3.5, 0.0, 2.0, 0.0, 4.0, 2.0, 0.0, 0.0, 2.0};
	std::vector<double> counts_double(counts.begin(), counts.end());
	
	auto best_match = [&](std::vector<double> scale_template, std::string label)
	{
		double best_valid_score = std::numeric_limits<double>::min();
		int best_valid_root = -1;
		double best_valid_ratio = -1.0;
		double fallback_score = std::numeric_limits<double>::min();
		int fallback_root = 0;
		double fallback_ratio = 1.0;
		
		double total = std::accumulate(counts.begin(), counts.end(), 0.0);
		
		// 1. Duplicate the containers to safely sort them in-place
		std::vector<double> sorted_counts(counts.begin(), counts.end());
		std::vector<double> sorted_template(scale_template.begin(), scale_template.end());

		// 2. Sort descending (.sortedDescending())
		std::sort(sorted_counts.begin(), sorted_counts.end(), std::greater<double>());
		std::sort(sorted_template.begin(), sorted_template.end(), std::greater<double>());

		// 3. Handle safely if sizes don't match (Kotlin's .zip() drops extra elements)
		size_t safe_size = std::min(sorted_counts.size(), sorted_template.size());

		// 4. Zip and Sum (.zip().sumOf { it.first * it.second })
		double max_possible_score = std::inner_product(
		    sorted_counts.begin(), 
			sorted_counts.begin() + safe_size, // Bounds the loop to the smaller vector
			sorted_template.begin(), 
			0.0                                // Initial sum value
			);
		
		double rotated[12] = { 0 }; 
		double in_scale_score = 0.0; // Scale notes
		double off_scale_score = 0.0; // Non scale notes
		double missing_score = 0.0; // Missing scale notes
		double off_scale_ratio = 0.0;
		
		for (int shift = 0; shift < 12; shift++) 
		{
			for (int i = 0; i < 12; ++i) {
				// The modulo (%) operator can behave differently with negative numbers in C++, 
				// but because we add 12 inside the bracket, it remains safely positive.
				rotated[i] = scale_template[(i - shift + 12) % 12];
			}
			
			for (int i = 0; i < 12; ++i) {
				in_scale_score += counts_double[i] * rotated[i];
			}
			
			for (int i = 0; i < 12; ++i) {
				// If rotated[i] is 0.0, multiply by 1.0 (keep the count). Otherwise, multiply by 0.0.
				off_scale_score += counts_double[i] * (rotated[i] == 0.0 ? 1.0 : 0.0);
			}
			
			// sums up the values in rotated where a note or slot exists in the template(rotated[it] > 0.0) 
			// but was completely missing from the user's input (countsDouble[it] == 0.0).
			for (int i = 0; i < 12; ++i) {
				if (rotated[i] > 0.0 && counts_double[i] == 0.0) {
					missing_score += rotated[i];
				}
			}
			
			off_scale_ratio = (total > 0.0 ? off_scale_score / total : 0.0);
			
			double adjusted_weight = off_scale_penalty_weight * (1.0 + adaptive_penalty_strength * std::pow(off_scale_ratio, non_linear_penalty_power));
			double score = in_scale_score - adjusted_weight * off_scale_score - missing_notes_penalty_weight * missing_score;
			
			if (score > fallback_score) {
				fallback_score = score;
				fallback_root = shift;
				fallback_ratio = off_scale_ratio;
			}
			
			if (off_scale_ratio <= off_scale_rejected_threshold && score > best_valid_score) 
			{
				best_valid_score = score;
				best_valid_root = shift;
				best_valid_ratio = off_scale_ratio;
			}			
		}
		
		bool rejected = best_valid_root == -1;
        double chosen_score = rejected ? fallback_score : best_valid_score;
        int chosen_root = rejected ? fallback_root : best_valid_root;
        double chosen_ratio = rejected ? fallback_ratio : best_valid_ratio;
        double confidence = (max_possible_score > 0.0) ? 100.0 * chosen_score / max_possible_score : 0.0;
        double bounded_confidence = std::max(0.0, std::min(100.0, confidence));
        std::string scale_name = rejected ? "No Clear Match (" + label + ")" : notes_names[chosen_root] + " " + label;

		// Return the result with proper struct initialization
		return scale_match_result_t{
			label,                                 // scale_type
			chosen_root,                          // root_index
			scale_name,                           // scale_name
			chosen_score,                         // score
			rejected ? 0.0 : bounded_confidence, // confidence
			chosen_ratio,                         // of_scale_ratio
			rejected                              // rejected_by_threshold
		};
	};
	
	// Call the	lambda for both major and minor scales
	std::map<std::string, scale_match_result_t> results;
	results["major"] = best_match(major_template, "Major");
	results["harmonic_minor"] = best_match(minor_template, "Harmonic Minor");
	
	return results;
}

std::vector<std::unordered_map<std::string, std::any>> 
	MidiFileAnalyzer::combine_segments_rows(
		std::vector<std::unordered_map<std::string, std::any>> segments_rows)
{
	if (segments_rows.empty()) return {};
	
	// Create a copy of the rows to be sorted 
	std::vector<std::unordered_map<std::string, std::any>> sorted_rows = segments_rows;
	
	// 2. Sort using std::any_cast for type extractions
	std::sort(sorted_rows.begin(),
		sorted_rows.end(),
		[](const auto& a, const auto& b) {
			// std::forward_as_tuple safely accepts the temporary strings returned by std::any_cast
			return std::forward_as_tuple(
			    std::any_cast<std::string>(a.at("segment_kind")),
				std::any_cast<int>(a.at("variant_index")),
				std::any_cast<std::string>(a.at("best_major_scale")),
				std::any_cast<std::string>(a.at("best_harmonic_minor_scale")),
				std::any_cast<int>(a.at("start_note_index")),
				std::any_cast<int>(a.at("end_note_index"))) < std::forward_as_tuple(
			    std::any_cast<std::string>(b.at("segment_kind")),
				std::any_cast<int>(b.at("variant_index")),
				std::any_cast<std::string>(b.at("best_major_scale")),
				std::any_cast<std::string>(b.at("best_harmonic_minor_scale")),
				std::any_cast<int>(b.at("start_note_index")),
				std::any_cast<int>(b.at("end_note_index")));
		});
	
	std::vector<std::unordered_map<std::string, std::any>> combined;
	
	std::unordered_map<std::string, int> combined_indices = {
		{ "non_top", 0 },
		{ "top", 0 }
	};
	
	std::unordered_map<std::string, std::any>* current = nullptr;
	
	// Call this before starting the row-parsing loop
	combined.reserve(segments_rows.size()); 
	
	for (auto& row : sorted_rows) {
		
		// Explicitly evaluate the condition and store it in a boolean variable
		bool same_signature = (current != nullptr) &&
		    (std::any_cast<std::string>(current->at("segment_kind"))          == std::any_cast<std::string>(row.at("segment_kind"))) &&
		    (std::any_cast<int>(current->at("variant_index"))                 == std::any_cast<int>(row.at("variant_index"))) &&
		    (std::any_cast<std::string>(current->at("best_major_scale"))      == std::any_cast<std::string>(row.at("best_major_scale"))) &&
		    (std::any_cast<std::string>(current->at("best_harmonic_minor_scale")) == std::any_cast<std::string>(row.at("best_harmonic_minor_scale")));

		
		bool touches_current = (current != nullptr) &&
			(std::any_cast<int>(row.at("start_note_index")) <= (std::any_cast<int>(current->at("end_note_index")) + 1));
		
		// If the current row is compatible with the previous one, merge them
		if (same_signature && touches_current) {
			// We dereference 'current' cleanly using (*current) to modify map elements
			auto& curr = *current;

			curr["end_note_index"] = std::max(std::any_cast<int>(curr["end_note_index"]), std::any_cast<int>(row.at("end_note_index")));
			curr["end_time_seconds"] = std::max(std::any_cast<double>(curr["end_time_seconds"]), std::any_cast<double>(row.at("end_time_seconds")));
    
			curr["top_note_count_min"] = std::min(std::any_cast<int>(curr["top_note_count_min"]), std::any_cast<int>(row.at("top_note_count")));
			curr["top_note_count_max"] = std::max(std::any_cast<int>(curr["top_note_count_max"]), std::any_cast<int>(row.at("top_note_count")));
    
			curr["non_top_note_count_min"] = std::min(std::any_cast<int>(curr["non_top_note_count_min"]), std::any_cast<int>(row.at("non_top_note_count")));
			curr["non_top_note_count_max"] = std::max(std::any_cast<int>(curr["non_top_note_count_max"]), std::any_cast<int>(row.at("non_top_note_count")));
    
			curr["min_top_percentage"] = std::min(std::any_cast<double>(curr["min_top_percentage"]), std::any_cast<double>(row.at("top_note_percentage")));
			curr["max_top_percentage"] = std::max(std::any_cast<double>(curr["max_top_percentage"]), std::any_cast<double>(row.at("top_note_percentage")));
    
			curr["min_non_top_percentage"] = std::min(std::any_cast<double>(curr["min_non_top_percentage"]), std::any_cast<double>(row.at("non_top_note_percentage")));
			curr["max_non_top_percentage"] = std::max(std::any_cast<double>(curr["max_non_top_percentage"]), std::any_cast<double>(row.at("non_top_note_percentage")));
    
			curr["min_major_confidence"] = std::min(std::any_cast<double>(curr["min_major_confidence"]), std::any_cast<double>(row.at("best_major_confidence")));
			curr["max_major_confidence"] = std::max(std::any_cast<double>(curr["max_major_confidence"]), std::any_cast<double>(row.at("best_major_confidence")));
    
			curr["min_harmonic_minor_confidence"] = std::min(std::any_cast<double>(curr["min_harmonic_minor_confidence"]), std::any_cast<double>(row.at("best_harmonic_minor_confidence")));
			curr["max_harmonic_minor_confidence"] = std::max(std::any_cast<double>(curr["max_harmonic_minor_confidence"]), std::any_cast<double>(row.at("best_harmonic_minor_confidence")));
    
			curr["merged_window_count"] = std::any_cast<int>(curr["merged_window_count"]) + 1;

		}
		else {
			// Kotlin: if (current != null) combined.add(current!!)
			// Handled perfectly because our pointer already points to the element inside 'combined' if initialized.
    
			std::string kind = std::any_cast<std::string>(row.at("segment_kind"));
    
			// Kotlin: combinedIndices[kind] = (combinedIndices[kind] ?: 0) + 1
			// C++ map operators default uninitialized keys to 0 automatically.
			combined_indices[kind] = combined_indices[kind] + 1;

			// Kotlin: current = linkedMapOf(...)
			// To maintain safety without dangling pointer crashes, push a new blank map into 'combined' vector 
			// and point 'current' directly to its address inside the container.
			combined.push_back(std::unordered_map<std::string, std::any>());
			current = &combined.back();
			auto& curr = *current;

			curr["segment_kind"] = kind;
			curr["combined_index"] = combined_indices[kind];
			curr["variant_index"] = row.at("variant_index");
			curr["start_note_index"] = row.at("start_note_index");
			curr["end_note_index"] = row.at("end_note_index");
			curr["start_time_seconds"] = row.at("start_time_seconds");
			curr["end_time_seconds"] = row.at("end_time_seconds");
			curr["window_length_notes"] = row.at("window_length_notes");
			curr["top_note_count_min"] = row.at("top_note_count");
			curr["top_note_count_max"] = row.at("top_note_count");
			curr["non_top_note_count_min"] = row.at("non_top_note_count");
			curr["non_top_note_count_max"] = row.at("non_top_note_count");
			curr["min_top_percentage"] = row.at("top_note_percentage");
			curr["max_top_percentage"] = row.at("top_note_percentage");
			curr["min_non_top_percentage"] = row.at("non_top_note_percentage");
			curr["max_non_top_percentage"] = row.at("non_top_note_percentage");
			curr["top_7_notes"] = row.at("top_7_notes");
			curr["top_7_vector"] = row.at("top_7_vector");
			curr["best_major_scale"] = row.at("best_major_scale");
			curr["best_major_score"] = row.at("best_major_score");
			curr["min_major_confidence"] = row.at("best_major_confidence");
			curr["max_major_confidence"] = row.at("best_major_confidence");
			curr["best_harmonic_minor_scale"] = row.at("best_harmonic_minor_scale");
			curr["best_harmonic_minor_score"] = row.at("best_harmonic_minor_score");
			curr["min_harmonic_minor_confidence"] = row.at("best_harmonic_minor_confidence");
			curr["max_harmonic_minor_confidence"] = row.at("best_harmonic_minor_confidence");
			curr["merged_window_count"] = 1;
		}

	}
	
	return combined;
}


std::vector<std::unordered_map<std::string, std::any>>  MidiFileAnalyzer::annotate_dominant_scale_context(
	std::vector<std::unordered_map<std::string, std::any>> segments_rows)
{
	if (segments_rows.empty()) return { };
	
	// Create the target vector and pre-allocate memory for performance
	std::vector<std::unordered_map<std::string, std::any>> annotated;
	annotated.reserve(segments_rows.size());

	// Loop through and copy each map
	for (const auto& row : segments_rows) {
		annotated.push_back(row); // This makes a deep copy of the map)
	}
	
	std::unordered_map<
    std::string, 
    std::vector<std::unordered_map<std::string, std::any>>
		> grouped;
	
	for (const auto& row : annotated) {
		// Extract the key as a string (Kotlin: as String)
		std::string kind = std::any_cast<std::string>(row.at("segment_kind"));
    
		// Access the group and append the row
		grouped[kind].push_back(row);
	}
	
	// Declare a pointer before the loop to hold the address of the row list
	std::vector<std::unordered_map<std::string, std::any>>* target_row_list = nullptr;

	// Iterate through the map
	for (auto& [key, row_list] : grouped) {

		// Sort each vector based on the "start_time_seconds" key
		std::sort(row_list.begin(),
			row_list.end(),
			[](const auto& a, const auto& b) {
				return std::any_cast<double>(a.at("start_time_seconds")) < 
				       std::any_cast<double>(b.at("start_time_seconds"));
			});

		// Capture the address of this specific list so it survives outside the loop
		// (Replace this condition if you only want a specific key's list)
		target_row_list = &row_list; 
		
		std::optional<std::string> global_major_scale;
		std::optional<std::string> global_minor_scale;
		
		// Use it later down here by checking if it was successfully assigned
		if (target_row_list != nullptr) {
			// We dereference it back into a reference for clean syntax matching your last lines
			auto& row_list = *target_row_list;

			// Your last two lines now compile and run perfectly down here:
			global_major_scale = weighted_winner(row_list, "best_major_scale", "max_major_confidence");
			global_minor_scale = weighted_winner(row_list, "best_harmonic_minor_scale", "max_harmonic_minor_confidence");
		}
		
		// Loop with an index tracker 
		for (size_t rowIdx = 0; rowIdx < row_list.size(); ++rowIdx) {
			// Get a mutable reference to the current row map
			auto& row = row_list[rowIdx];

			// Unpack multi-variable returns using C++17 structured bindings
			auto[local_major_scale, local_major_ratio] = local_majority
				(
			    row_list, 
				rowIdx, 
				"best_major_scale", 
				"max_major_confidence", 
				local_context_seconds * seconds_to_ticks);

			auto[local_minor_scale, local_minor_ratio] = local_majority
				(
			    row_list, 
				rowIdx, 
				"best_harmonic_minor_scale", 
				"max_harmonic_minor_confidence", 
				local_context_seconds * seconds_to_ticks);
			
			// Assign global major/minor scales (Kotlin: globalMajorScale ?: "Fallback")
			row["global_major_scale"] = global_major_scale.value_or("No Clear Match (Major)");
			row["global_harmonic_minor_scale"] = global_minor_scale.value_or("No Clear Match (Minor)");

			// Assign section major/minor scales (Kotlin: localMajorScale ?: fallback string from row)
			row["section_major_scale"] = local_major_scale.value_or(
			    std::any_cast<std::string>(row.at("global_major_scale"))
			    );

			row["section_harmonic_minor_scale"] = local_minor_scale.value_or(
			    std::any_cast<std::string>(row.at("global_harmonic_minor_scale"))
			    );

			//  Assign rounded ratios
			row["section_major_ratio"] = Utils::round_to_three(local_major_ratio);
			row["section_harmonic_minor_ratio"] = Utils::round_to_three(local_minor_ratio);
			
			// Calculate the filtered major scale value
			std::string filtered_major = choose_filtered_scale(
			    std::any_cast<std::string>(row.at("best_major_scale")),
				std::any_cast<double>(row.at("max_major_confidence")),
				std::any_cast<std::string>(row.at("section_major_scale")),
				local_major_ratio, // This is already a primitive double from your localMajority call
				std::any_cast<std::string>(row.at("global_major_scale")));
			
			// Calculate the filtered minor scale value
			std::string filtered_minor = choose_filtered_scale(
			    std::any_cast<std::string>(row.at("best_harmonic_minor_scale")),
				std::any_cast<double>(row.at("max_harmonic_minor_confidence")),
				std::any_cast<std::string>(row.at("section_harmonic_minor_scale")),
				local_minor_ratio, // Primal double variable from your structured binding
				std::any_cast<std::string>(row.at("global_harmonic_minor_scale")));

			// 2. Assign both calculated results back into the row map
			row["filtered_major_scale"] = filtered_major;
			row["filtered_harmonic_minor_scale"] = filtered_minor;			
		}
		
		// 512
	}
	
	

	
	
	
	
	
}

std::optional<std::string> MidiFileAnalyzer::weighted_winner(
    const std::vector<std::unordered_map<std::string,
	std::any>>& rows,
	const std::string& scaleKey,
	const std::string& confidenceKey)
{
	std::unordered_map<std::string, double> votes;

	for (const auto& row : rows) {
		std::string scale_name = std::any_cast<std::string>(row.at(scaleKey));

		if (!is_clear_scale(scale_name)) {
			continue;
		}

		// C++ maps automatically default uninitialized keys to 0.0
		votes[scale_name] += vote_weight(row, confidenceKey);
	}

	// return if (votes.isEmpty()) null else votes.maxByOrNull { it.value }?.key
	if (votes.empty()) {
		return std::nullopt; // Returns 'null' state safely [1]
	}

	// Find the element with the maximum value in the map
	auto max_it = std::max_element(
	    votes.begin(), 
		votes.end(), 
		[](const auto& pairA, const auto& pairB) {
			return pairA.second < pairB.second; // Compare map values (votes)
		});

	// Return the key of the highest voted item [1]
	return max_it->first; 
}

bool MidiFileAnalyzer::is_clear_scale(const std::string& scale_name)
{
	return scale_name.find("No Clear Match") != 0;
}

double MidiFileAnalyzer::vote_weight(const std::unordered_map<std::string, std::any>& row, const std::string& confidence_key) {
	// Calculate duration with a minimum threshold of 0.001 seconds
	double start_time = std::any_cast<double>(row.at("start_time_seconds"));
	double end_time = std::any_cast<double>(row.at("end_time_seconds"));
	double duration = std::max(end_time - start_time, 0.001);

	// Safely cast confidenceKey 
	double confidence = 0.0;
    
	// Check if the key exists and if its underlying type is double
	if (row.count(confidence_key) && row.at(confidence_key).type() == typeid(double)) {
		confidence = std::any_cast<double>(row.at(confidence_key));
	}
    
	confidence = std::max(confidence, 0.0);

	// return duration * max(confidence, 1.0)
	return duration * std::max(confidence, 1.0);
}

std::pair<std::optional<std::string>, double> MidiFileAnalyzer::local_majority(
    const std::vector<std::unordered_map<std::string,
	std::any>>& rows,
	size_t row_idx,
	const std::string& scale_key,
	const std::string& confidence_key,
	double context_window) {
	const auto& centerRow = rows[row_idx];
	double centerStart = std::any_cast<double>(centerRow.at("start_time_seconds")) - context_window;
	double centerEnd = std::any_cast<double>(centerRow.at("end_time_seconds")) + context_window;
    
	std::unordered_map<std::string, double> votes;

	for (const auto& candidate_row : rows) {
		double candidate_end = std::any_cast<double>(candidate_row.at("end_time_seconds"));
		double candidate_start = std::any_cast<double>(candidate_row.at("start_time_seconds"));

		if (candidate_end < centerStart) {
			continue;
		}
		// Since rows are pre-sorted by start_time_seconds, we can break early!
		if (candidate_start > centerEnd) {
			break; 
		}

		std::string scale_name = std::any_cast<std::string>(candidate_row.at(scale_key));
		if (!is_clear_scale(scale_name)) {
			continue;
		}

		votes[scale_name] += vote_weight(candidate_row, confidence_key);
	}

	if (votes.empty()) {
		return { std::nullopt, 0.0 };
	}

	// Calculate total votes sum
	double totalVotes = 0.0;
	for (const auto& [name, weight] : votes) {
		totalVotes += weight;
	}

	// Find the item with the maximum value
	auto max_it = std::max_element(
	    votes.begin(), 
		votes.end(), 
		[](const auto& pairA, const auto& pairB) {
			return pairA.second < pairB.second;
		});

	if (max_it == votes.end()) {
		return { std::nullopt, 0.0 };
	}

	std::string majority_name = max_it->first;
	double majority_ratio = max_it->second / totalVotes;

	return { majority_name, majority_ratio };
}

std::string MidiFileAnalyzer::choose_filtered_scale(
		const std::string& detected_scale,
	double detected_confidence,
	const std::string& section_scale,
	double section_ratio,
	const std::string& global_scale)
{
	std::string preferred_scale = is_clear_scale(section_scale) ? section_scale : global_scale;

	// Fallbacks for uncalculated / messy scales
	if (!is_clear_scale(preferred_scale)) return detected_scale;
	if (!is_clear_scale(detected_scale)) return preferred_scale;
	if (detected_scale == preferred_scale) return detected_scale;
    
	// lowConfidenceLevel rule
	if (detected_confidence < low_confidence_level) return preferred_scale;

	// sectionBiasRatio override check
	if (section_ratio >= section_bias_ratio) {
		if (detected_confidence >= (local_override_confidence_threshold + 5.0)) {
			return detected_scale;
		}
		return preferred_scale;
	}
	
	// overrideMajorityRatio rule
	if (section_ratio >= override_majority_ratio && detected_confidence < (local_override_confidence_threshold + 2.0)) {
		return preferred_scale;
	}

	// Final high confidence check
	if (detected_confidence >= local_override_confidence_threshold) return detected_scale;
    
	return preferred_scale;
}
