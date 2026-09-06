/**
* @file		instrumentAsjSynthPreset.h
*	@author		Nahum Budin
*	@date		28-8-2026
*	@version	1.0	Initial release
*					
*	@brief		Implements an AsjSynth preset instrument.
*	
*	History:\n
*	
*/

#pragma once

#include "instrument.h"

class InstrumentAsjSynthPreset : public Instrument
{
public:
	InstrumentAsjSynthPreset(int preset_id, AdjSynth *adj_synth, _settings_params_t *external_settings);

	~InstrumentAsjSynthPreset();
	
	int get_preset_id();
	
	void note_on_handler(uint8_t channel, uint8_t note, uint8_t velocity);
	void note_off_handler(uint8_t channel, uint8_t note, uint8_t velocity);
	void change_program_handler(uint8_t channel, uint8_t program);
	void channel_pressure_handler(uint8_t channel, uint8_t val);
	void controller_event_handler(uint8_t channel, uint8_t num, uint8_t val);
	void pitch_bend_handler(uint8_t channel, int pitch);
	void sysex_handler(uint8_t *message, int len);
	
	int set_default_settings_parameters(_settings_params_t *params = NULL, int prog = -1);
	
	int set_instrument_settings(_settings_params_t *preset);

	int events_handler(int moduleid, int paramid, int val, _settings_params_t *params, int program = -1);
	int events_handler(int moduleid, int paramid, double val, _settings_params_t *params, int program = -1);
	int events_handler(int moduleid, int paramid, bool, _settings_params_t *params, int program = -1);
	int events_handler(int moduleid, int paramid, string, _settings_params_t *params, int program = -1);
	
private:
	int preset_id;
	
	
	
};



