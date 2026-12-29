/**
* @file		instrumentWaveformSynthesizer.cpp
*	@author		Nahum Budin
*	@date		12-Dec-2026
*	@version	1.0	Initial release
*					
*	@brief		Implements a Waveform Synthesizer instrument.
*	
*	History:\n
*	
*/

#include "instrumentWaveformSynthesizer.h"

#include "../AdjSynth/adjSynth.h"


InstrumentWaveformSynthesizer::InstrumentWaveformSynthesizer(AdjSynth *adj_synth, _settings_params_t *external_settings)
	: Instrument(_INSTRUMENT_NAME_WAVEFORM_SYNTH_STR_KEY, true, true, false,
					NULL, NULL, adj_synth, external_settings, _INSTRUMENT_TYPE_PLAYING)
{
	adjheart_synth = adj_synth;
	
	alsa_midi_sequencer_events_handler->set_instrument(this);
	
	init_analog_synth_default_settings(active_settings_params);
	// Adjust the specific settings parameters that are relevant to the Waveform synthesizer instrument
	init_specific_waveform_synthesizer_default_settings(active_settings_params);
	instrument_settings_manager->set_all_params_type(active_settings_params, "waveform-synthesizer-preset");
	
	// Set ADSR_1 and LFO_1 as the osc freq modulators.
	AdjSynth::get_instance()->vco_event_int(
		_OSC_1_EVENT,
		_OSC_FREQ_MOD_LFO,
		_LFO_1,
		this->active_settings_params,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	AdjSynth::get_instance()->vco_event_int(
		_OSC_1_EVENT,
		_OSC_FREQ_MOD_ENV,
		_ENV_1,
		this->active_settings_params,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	// Set ADSR_2 and LFO_2 as the osc amp modulators.
	AdjSynth::get_instance()->vco_event_int(
		_OSC_1_EVENT,
		_OSC_AMP_MOD_LFO,
		_LFO_2,
		this->active_settings_params,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	AdjSynth::get_instance()->vco_event_int(
		_OSC_1_EVENT,
		_OSC_AMP_MOD_ENV,
		_ENV_2,
		this->active_settings_params,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	// Set ADSR_3 and LFO_3 as the Filter 1 frequency modulators.
	AdjSynth::get_instance()->filter_event(
		_FILTER_1_EVENT,
		_FILTER_FREQ_MOD_LFO,
		_LFO_3,
		this->active_settings_params,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	AdjSynth::get_instance()->filter_event(
		_FILTER_1_EVENT,
		_FILTER_FREQ_MOD_ENV,
		_ENV_3,
		this->active_settings_params,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	// Set ADSR_4 and LFO_4 as the Filter 2 frequency modulators.
	AdjSynth::get_instance()->filter_event(
		_FILTER_2_EVENT,
		_FILTER_FREQ_MOD_LFO,
		_LFO_4,
		this->active_settings_params,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	AdjSynth::get_instance()->filter_event(
		_FILTER_2_EVENT,
		_FILTER_FREQ_MOD_ENV,
		_ENV_4,
		this->active_settings_params,
		_WAVEFORM_SYNTH_PROGRAM_24);	
}

InstrumentWaveformSynthesizer::~InstrumentWaveformSynthesizer()
{
}

void InstrumentWaveformSynthesizer::note_on_handler(uint8_t channel, uint8_t note, uint8_t velocity)
{
	adjheart_synth->midi_play_note_on(channel, note, velocity, 0, _WAVEFORM_SYNTH_PROGRAM_24);
}

void InstrumentWaveformSynthesizer::note_off_handler(uint8_t channel, uint8_t note, uint8_t velocity)
{
	adjheart_synth->midi_play_note_off(channel, note, 0, 0, _WAVEFORM_SYNTH_PROGRAM_24);
}

void InstrumentWaveformSynthesizer::change_program_handler(uint8_t channel, uint8_t program)
{
}

void InstrumentWaveformSynthesizer::channel_pressure_handler(uint8_t channel, uint8_t val)
{
}

void InstrumentWaveformSynthesizer::controller_event_handler(uint8_t channel, uint8_t num, uint8_t val)
{
	int res = 0;
	
	// All Notes/Sounds Off handler (ignore channel) TODO: channel
	if ((num == _MIDI_ALL_SOUNDS_OFF) || (num == _MIDI_ALL_NOTES_OFF))
	{
		for (int v = 0; v < _SYNTH_MAX_NUM_OF_VOICES; v++)
		{
			adjheart_synth->synth_voice[v]->audio_voice->set_inactive();
			adjheart_synth->synth_voice[v]->audio_voice->reset_wait_for_not_active();
		}
	}
	else if (num == _MIDI_EVENT_CHANNEL_VOLUME_BYTE_2)
	{
		//AdjSynth::get_instance()->audio_out->set_master_volume(val);
		//AdjSynth::get_instance()->set
		
		adjheart_synth->polyphonic_mixer_event(
			_POLYPHONIC_MIXER_EVENT, 
			_MIXER_CHAN_1_LEVEL + channel,
			val,
			adjheart_synth->get_active_common_params(),
			_WAVEFORM_SYNTH_PROGRAM_24);
	}
	else if (num == _MIDI_EVENT_CHANNEL_BALANCE_BYTE_2)
	{
		//AdjSynth::get_instance()->amp_event();

		adjheart_synth->polyphonic_mixer_event(
			_POLYPHONIC_MIXER_EVENT,
			_MIXER_CHAN_1_PAN + channel,
			val,
			adjheart_synth->get_active_common_params(),
			_WAVEFORM_SYNTH_PROGRAM_24);
	}
	else if (num == _MIDI_EVENT_CHANNEL_SEND_BYTE_2)
	{
		adjheart_synth->polyphonic_mixer_event(
			_POLYPHONIC_MIXER_EVENT,
			_MIXER_CHAN_1_SEND + channel,
			val,
			adjheart_synth->get_active_common_params(),
			_WAVEFORM_SYNTH_PROGRAM_24);
	}
	else if (num == _MIDI_EVENT_CHANNEL_PAN_MOD_LFO_LEVEL_BYTE_2)
	{
		adjheart_synth->polyphonic_mixer_event(
			_POLYPHONIC_MIXER_EVENT,
			_MIXER_CHAN_1_PAN_MOD_LFO_LEVEL + channel,
			val,
			adjheart_synth->get_active_common_params(),
			_WAVEFORM_SYNTH_PROGRAM_24);
	}
	else if (num == _MIDI_EVENT_CHANNEL_PAN_MOD_LFO_SELECT_BYTE_2)
	{
		adjheart_synth->polyphonic_mixer_event(
			_POLYPHONIC_MIXER_EVENT,
			_MIXER_CHAN_1_PAN_MOD_LFO + channel,
			val,
			adjheart_synth->get_active_common_params(),
			_WAVEFORM_SYNTH_PROGRAM_24);
	}
}

void InstrumentWaveformSynthesizer::pitch_bend_handler(uint8_t channel, int pitch)
{
}

void InstrumentWaveformSynthesizer::sysex_handler(uint8_t *message, int len)
{
}

int InstrumentWaveformSynthesizer::set_default_settings_parameters(_settings_params_t *params, int prog)
{

	return 0;
}

int InstrumentWaveformSynthesizer::set_instrument_settings(_settings_params_t *preset)
{
	return 0;
}

int InstrumentWaveformSynthesizer::init_analog_synth_default_settings(_settings_params_t *params)
{
	int res = 0;
	
	res = adjheart_synth->set_default_preset_parameters_amp(params, _WAVEFORM_SYNTH_PROGRAM_24);
	res |= adjheart_synth->set_default_preset_parameters_distortion(params, _WAVEFORM_SYNTH_PROGRAM_24);
	res |= adjheart_synth->set_default_preset_parameters_filter(params, _WAVEFORM_SYNTH_PROGRAM_24);
	res |= adjheart_synth->set_default_preset_parameters_kps(params, _WAVEFORM_SYNTH_PROGRAM_24);
	res |= adjheart_synth->set_default_preset_parameters_modulators(params, _WAVEFORM_SYNTH_PROGRAM_24);
	res |= adjheart_synth->set_default_preset_parameters_mso(params, _WAVEFORM_SYNTH_PROGRAM_24);
	res |= adjheart_synth->set_default_preset_parameters_noise(params, _WAVEFORM_SYNTH_PROGRAM_24);
	res |= adjheart_synth->set_default_preset_parameters_pad(params, _WAVEFORM_SYNTH_PROGRAM_24);
	res |= adjheart_synth->set_default_preset_parameters_vco(params, _WAVEFORM_SYNTH_PROGRAM_24);
	
	
	return res;
}

int InstrumentWaveformSynthesizer::init_specific_waveform_synthesizer_default_settings(_settings_params_t *params)
{
	int res = 0;
	
	res |= instrument_settings_manager->set_bool_param_value(
		params,
		"adjsynth.osc1.enabled",
		true,
		_SET_VALUE,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	res |= instrument_settings_manager->set_int_param_value(
		params,
		"adjsynth.osc1.send_filter_1",
		80,
		_SET_VALUE,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	res |= instrument_settings_manager->set_int_param_value(
		params,
		"adjsynth.osc1.send_filter_2",
		80,
		_SET_VALUE,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	// Use ADSR 1 for amplitude modulation envelope
	res |= instrument_settings_manager->set_int_param_value(
		params,
		"adjsynth.osc1.amp_modulation_env_num",
		_ENV_1,
		_SET_VALUE,
		_WAVEFORM_SYNTH_PROGRAM_24);

	// Set the amplitude modulation envelope level to 100%
	res |= instrument_settings_manager->set_int_param_value(
		params,
		"adjsynth.osc1.amp_modulation_env_level",
		100,
		_SET_VALUE,
		_WAVEFORM_SYNTH_PROGRAM_24);
	
	return res;
}

int InstrumentWaveformSynthesizer::events_handler(int moduleid, int paramid, int val, _settings_params_t *params, int program)
{
	
	
	return 0;
}

int InstrumentWaveformSynthesizer::events_handler(int moduleid, int paramid, double val, _settings_params_t *params, int program)
{
	return 0;
}
int InstrumentWaveformSynthesizer::events_handler(int moduleid, int paramid, bool val, _settings_params_t *params, int program)
{
	return 0;
}
int InstrumentWaveformSynthesizer::events_handler(int moduleid, int paramid, string val, _settings_params_t *params, int program)
{
	return 0;
}

int InstrumentWaveformSynthesizer::get_int_parameter(int instID, int param_id)
{
	if (instID != _WAVEFORM_SYNTH_EVENT)
	{
		return -1;
	}
	
	int res = -1;
	_settings_int_param_t int_param;
	
	if (param_id == _WAVEFORM_SYNTH_DETUNE_OCTAVE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.tune_offset_oct",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_DETUNE_SEMITONES)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.tune_offset_semitones",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_DETUNE_CENTS)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.tune_offset_cents",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER_SEND_1)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.send_filter_1",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER_SEND_2)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.send_filter_2",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_LFO_WAVEFORM)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_1.waveform",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_LFO_MODE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.freq_modulation_lfo_num",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_LFO_RATE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_1.rate",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}	
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_LFO_SYMMETRY)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_1.symmetry",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_LFO_LEVEL)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.freq_modulation_lfo_level",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_ENV_A)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_1.attack",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_ENV_D)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_1.decay",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_ENV_S)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_1.sustain",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_ENV_R)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_1.release",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FREQ_MOD_ENV_LEVEL)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.freq_modulation_env_level",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_LFO_WAVEFORM)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_2.waveform",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_LFO_MODE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.amp_modulation_lfo_num",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_LFO_RATE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_2.rate",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_LFO_SYMMETRY)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_2.symmetry",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_LFO_LEVEL)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.amp_modulation_lfo_level",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_ENV_A)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_2.attack",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_ENV_D)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_2.decay",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_ENV_S)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_2.sustain",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_ENV_R)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_2.release",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_AMP_MOD_ENV_LEVEL)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.amp_modulation_env_level",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_LEVEL_1)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_level_1",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_LEVEL_2)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_level_2",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_LEVEL_3)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_level_3",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_LEVEL_4)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_level_4",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_LEVEL_5)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_level_5",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_LEVEL_6)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_level_6",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_LEVEL_7)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_level_7",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_LEVEL_8)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_level_8",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_DETUNE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_detune",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_HARMONY_DISTORTION)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.osc1.unison_distortion",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter1.frequency",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_OCT)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter1.octave",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_Q)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter1.q",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_KBD_TRACK)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter1.keyboard_track",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_BAND)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter1.band",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_WAVEFORM)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_3.waveform",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_MODE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter1.freq_modulation_lfo_num",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_RATE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_3.rate",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_SYMMETRY)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_3.symmetry",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_LEVEL)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter1.freq_modulation_lfo_level",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_A)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_3.attack",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_D)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_3.decay",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_S)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_3.sustain",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_R)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_3.release",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_LEVEL)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter1.freq_modulation_env_level",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter2.frequency",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_OCT)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter2.octave",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_Q)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter2.q",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_KBD_TRACK)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter2.keyboard_track",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_BAND)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter2.band",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_WAVEFORM)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_4.waveform",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_MODE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter2.freq_modulation_lfo_num",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_RATE)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_4.rate",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_SYMMETRY)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.lfo_4.symmetry",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_LEVEL)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter2.freq_modulation_lfo_level",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_A)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_4.attack",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_D)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_4.decay",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_S)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_4.sustain",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_R)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.env_4.release",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_LEVEL)
	{
		
		res = instrument_settings_manager->get_int_param(
			active_settings_params,
			"adjsynth.filter2.freq_modulation_env_level",
			&int_param);
		
		if (res == _SETTINGS_KEY_FOUND)
		{
			return int_param.value;
		}
	}
	else if (param_id == _WAVEFORM_SYNTH_FILTER_2_TRACK_FILT_1)
	{
		
		//res = instrument_settings_manager->get_bool_param(
		//	active_settings_params,
		//	"adjsynth.filter2.track_filt_1",
		//	&int_param);
		//
		//if (res == _SETTINGS_KEY_FOUND)
		//{
		//	return int_param.value;
		//}
	}
	
	return res;
}


