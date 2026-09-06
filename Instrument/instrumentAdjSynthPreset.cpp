/**
* @file		instrumentAsjSynthPreset.cpp
*	@author		Nahum Budin
*	@date		28-8-2026
*	@version	1.0	Initial release
*					
*	@brief		Implements an AsjSynth preset instrument.
*	
*	History:\n
*	
*/

#include "instrumentAdjSynthPreset.h"

InstrumentAdjSynthPreset::InstrumentAdjSynthPreset(int preset_id, AdjSynth *adj_synth, _settings_params_t *external_settings)
	: Instrument(ModSynth::adj_synth_presets_str_keys[preset_id], 
					true, true, false,
					NULL, NULL, adj_synth, external_settings, _INSTRUMENT_TYPE_PLAYING),
	  preset_id(preset_id)
{
	adjheart_synth = adj_synth;
	preset_file_path = "";
	
	alsa_midi_sequencer_events_handler->set_instrument(this);
	
	init_analog_synth_default_settings(active_settings_params);
	
	instrument_settings_manager->set_all_params_type(active_settings_params, "adj_synth_settings_params");
}

InstrumentAdjSynthPreset::~InstrumentAdjSynthPreset()
{
}

int InstrumentAdjSynthPreset::get_preset_id()
{
	return preset_id;
}

std::string InstrumentAdjSynthPreset::get_preset_file_path()
{
	return preset_file_path;
}

std::string InstrumentAdjSynthPreset::get_preset_summary_string()
{
	return "";
}

std::string InstrumentAdjSynthPreset::get_preset_name()
{
	return "";
}

void InstrumentAdjSynthPreset::note_on_handler(uint8_t channel, uint8_t note, uint8_t velocity)
{
}

void InstrumentAdjSynthPreset::note_off_handler(uint8_t channel, uint8_t note, uint8_t velocity)
{
}

void InstrumentAdjSynthPreset::change_program_handler(uint8_t channel, uint8_t program)
{
}

void InstrumentAdjSynthPreset::channel_pressure_handler(uint8_t channel, uint8_t val)
{
}

void InstrumentAdjSynthPreset::controller_event_handler(uint8_t channel, uint8_t num, uint8_t val)
{
}

void InstrumentAdjSynthPreset::pitch_bend_handler(uint8_t channel, int pitch)
{
}

void InstrumentAdjSynthPreset::sysex_handler(uint8_t *message, int len)
{
}

int InstrumentAdjSynthPreset::set_default_settings_parameters(_settings_params_t *params, int prog)
{
	return 0;
}

int InstrumentAdjSynthPreset::set_instrument_settings(_settings_params_t *preset)
{
	return 0;
}

int InstrumentAdjSynthPreset::events_handler(int moduleid, int paramid, int val, _settings_params_t *params, int program)
{
	return 0;
}

int InstrumentAdjSynthPreset::events_handler(int moduleid, int paramid, double val, _settings_params_t *params, int program)
{
	return 0;
}

int InstrumentAdjSynthPreset::events_handler(int moduleid, int paramid, bool val, _settings_params_t *params, int program)
{
	return 0;
}

int InstrumentAdjSynthPreset::events_handler(int moduleid, int paramid, string val, _settings_params_t *params, int program)
{
	return 0;
}