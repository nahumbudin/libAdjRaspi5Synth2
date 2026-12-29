/**
 *	@file		adjSynthEventsHandlingWaveformSynth.cpp
 *	@author		Nahum Budin
 *	@date		12-Dec-2026
 *	@version	1.0
 *
 *	@brief		AdjHeart Synthesizer Waveform Synthesizer Events Handling
 *
 *	History:\n
 *
*		
*/

#include "adjSynth.h"

int AdjSynth::waveform_synth_event_int(int padid, int eventid, int val, _settings_params_t *params, int program)
{
	int value = val;
	int result = -1;
	
	
	
	return result;	
}


int AdjSynth::waveform_synth_event_bool(int padid, int eventid, bool val, _settings_params_t *params, int program)
{
	int result = -1;
	
	if (eventid == _WAVEFORM_SYNTH_ENABLE)
	{
		adj_synth_settings_manager->set_bool_param_value
			(params,
			"adjsynth.waveform_synth.enabled",
			val,
			_EXEC_CALLBACK,
			program);
		
		result = update_program_voices_parameter(program, "adjsynth.waveform_synth.enabled");
	}	
	
	return result;
}