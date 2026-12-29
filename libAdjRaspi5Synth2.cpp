/**
* @file		libAdjRaspi5Synth_1_1.cpp
*	@author		Nahum Budin
*	@date		15-Dec-2026
*	@version	1.2
*					1. Added Waveform Synthesizer instrument.
*
*	History:
*				ver1.1  22-Sep-2025
*					1. Code refactoring rename modules to instruments and patches to preset parameters.
*					2. Replacing all analog synthgesizers instruments Jack output ports
*						name and port names with AdjSynth names.
*					3. Add AdjSynth panic pushbutton
*					4. Added MIDI mixer Pan modulation LFO level and selection control definitions
 *					5. Added MIDI mixer Send control definition
 *					6. Added MIDI Player Backward and Forward control and auto loop back playing control.
 *					7. Added MIDI Player playback volume and speed control
 *					8. Added MIDI Mixer GUI update callbacks
 *					9. Added Hannond Organ interface
 *					10. Added FluidSynth initialization call.
*				Ver1.0  8-May-2024 Initial
*	
*\n
*
*
*
*	@brief		A raspberry Pi multi-core polyphonic music synthesizer library api.
*
*	\mainpage AdjHeart Polyphonic Synthesizer
*
*	This library was writen to run over a Raspberry Pi 5B.\n
*	The librarry implements a modular synthesizer \n
*
*
*	It provides a full API supporting all features incluuding callback functions for updates and events initiation.
*
*/

//#include "libAdjRaspi5Synth_1.h"



#include "utils\log.h"
#include <stdio.h>
#include <string>
#include <mutex>

#include "modSynth.h"
#include "./Settings/settings.h"

#include "Bluetooth\rspiBluetoothServicesQueuesVer.h"

#include "MIDI/midiStream.h"

#include "./LibAPI/synthesizer.h"

#include "./Instrument/instrumentsManager.h"
#include "./Instrument/instrumentControlBoxHandler.h"
#include "./Instrument/instrumentFluidSynth.h"
#include "./Instrument/instrumentMidiPlayer.h"
#include "./Instrument/instrumentMidiMapper.h"
#include "./Instrument/instrumentMidiMixer.h"
#include "./Instrument/instrumentAnalogReverbration.h"
#include "./Instrument/instrumentAnalogSynth.h"
#include "./Instrument/instrumentHammondOrgan.h"
#include "./Instrument/instrumentStringSynth.h"
#include "./Instrument/instrumentPADsynthesizer.h"
#include "./Instrument/instrumentMSOsynthesizer.h"
#include "./Instrument/instrumentWaveformSynthesizer.h"
#include "./Instrument/InstrumentKeyboardMapper.h"
#include "./Instrument/instrumentAnalogSynthPreset.h"

#include "./utils/xmlFiles.h"

#include "libAdjRaspi5Synth2.h"

static std::mutex pad_spectrum_mutex;

// Static storage for the registered callback
static analog_synth_selective_update_callback_t registered_analog_selective_update_callback = NULL;

/******************************************************************
 *********************** ModSynth Management API **************************
 ******************************************************************/

func_ptr_void_int_t callback_ptr_message_id = NULL;

/** The main modular synthesizer object instance */
ModSynth* mod_synthesizer;

Settings *settings_manager;


/**
*   @brief  Initializes the synthesizer engine.
*			Must be called first before any other call.
*   @param  none
*   @return 0 if done
*/
int mod_synth_init()
{
	// Debuger
	FILELog::ReportingLevel() = FILELog::FromString("DEBUG4");
	FILE* pFile = fopen("AdjRaspi5Synth_1.log", "a");
	Output2FILE::Stream() = pFile;
	FILE_LOG(logINFO) << "...";

	mod_synthesizer = ModSynth::get_instance(); // new ModSynth();

	return 0;
}

int mod_synth_init_fluid_synth()
{
	return mod_synthesizer->init_fluid_synth();
}

int mod_synth_start_audio()
{
	return mod_synthesizer->start_audio();
}

int mod_synth_stop_audio()
{
	return mod_synthesizer->stop_audio();
}

/**
 *	@brief  Start MP3 recording of the poly mixer output.
 *	@param	mode	Recording mode: _RECORDING_MODE_LEFT, _RECORDING_MODE_RIGHT, _RECORDING_MODE_STEREO, _RECORDING_MODE_MONO_MIX
 *			path	Output file path (e.g., "/tmp/recording.mp3")
 *			bitrate	MP3 bitrate in kbps (default 192)
 *			sample_rate Sample rate in Hz (default 44100)
 */

void mod_synth_start_mp3_recording(int mode, const std::string &path, int bitrate, int sample_rate)
{
	mod_synthesizer->jack_recorder->start_recording(mode, path, bitrate, sample_rate);
}

void mod_synth_stop_mp3_recording()
{
	mod_synthesizer->jack_recorder->stop_recording();
}

int mod_synth_init_bt_services()
{
	/* Inilize */
	Raspi3BluetoothQ* bluetooth = Raspi3BluetoothQ::get_instance();
	bluetooth->start_bt_main_thread();
	mod_synthesizer->get_bt_alsa_out()->start_bt_alsa_out_thread();
	return 0;
}

int mod_synth_deinit_bt_services()
{
	Raspi3BluetoothQ::stop_bt_main_thread();
	mod_synthesizer->get_bt_alsa_out()->stop_bt_alsa_out_thread();
	return 0;
}

/******************************************************************
 *********************** Instrumants API **************************
 ******************************************************************/

en_instruments_types_t mod_synth_get_instrument_type(en_instruments_ids_t inst_id)
{
	return mod_synthesizer->instruments_manager->get_instrument_type(inst_id);
}

/******************************************************************
 *********************** Midi Services API **************************
 ******************************************************************/

int mod_synth_init_ext_midi_services(int port_num)
{
	
	mod_synthesizer->init_midi_ext_interface(_MIDI_EXT_INTERFACE_SERIAL_PORT_NUM);

	return 0;
}

int mod_synth_deinit_ext_midi_services()
{
	
	return 0;
}

int mod_synth_init_midi_services()
{
	// Allocate midi blocks data memory pool
	allocate_midi_stream_messages_memory_pool(_MAX_MIDI_STREAM_MESSAGES_POOL_SIZE);
	allocate_raw_data_mssgs_memory_pool(_MAX_RAWDATA_MSSGS_POOL_SIZE);
	MidiStream::start_thread();


	return 0;
}

void mod_synth_on_exit()
{
	static bool cleanup_done = false;

	if (cleanup_done)
	{
		printf("mod_synth_on_exit: cleanup already performed, skipping\n");
		return;
	}

	printf("mod_synth_on_exit: performing cleanup\n");
	cleanup_done = true;
	
	//	jackExit(); ???
	mod_synth_deinit_bt_services();
	mod_synth_deinit_midi_services();
	
	
	ModSynth::get_instance()->get_fluid_synth()->get_fluid_synth_interface()->deinitialize_fluid_synthesizer();

	ModSynth::get_instance()->adj_synth->audio_manager->stop_audio_service();
}


int mod_synth_deinit_midi_services()
{
	MidiStream::stop_thread();

	return 0;
}

int mod_synth_get_synthesizer_num_of_polyphonic_voices() 
{ 
	return AdjSynth::get_instance()->get_num_of_voices(); 
}

int mod_synth_get_synthesizer_num_of_programs() 
{ 
	return AdjSynth::get_instance()->get_num_of_programs(); 
}


int mod_synth_get_cpu_utilization() 
{ 
	return ModSynth::cpu_utilization; 
}

std::list<std::string> mod_synth_get_midi_input_client_name_strings()
{
	std::list<std::string> names_list;
	std::string name;

	int num_of_names = mod_synthesizer->alsa_midi_system_control->get_num_of_input_midi_clients();

	for (int i = 0; i < num_of_names; i++)
	{
		mod_synthesizer->alsa_midi_system_control->get_midi_input_client_name_string(i, &name, true); // replace virtual clients names
		names_list.push_back(name);
	}

	return names_list;
}

int mod_synth_connect_midi_clients(std::string instrument_name, int in_client, int in_port, bool connect, bool use_index)
{
	std::string client_name;
	int client_num;
	bool client_found = false;
	int num_of_output_clients = mod_synthesizer->alsa_midi_system_control->get_num_of_output_midi_clients();

	if (num_of_output_clients > 0)
	{
		if (use_index)
		{
			for (client_num = 0; client_num < num_of_output_clients; client_num++)
			{
				mod_synthesizer->alsa_midi_system_control->get_midi_output_client_name_string(client_num, &client_name);
				if (client_name.find(instrument_name) != std::string::npos)
				{
					client_found = true;
					break;
				}
			}
		}
		else
		{
			client_num = mod_synthesizer->alsa_midi_system_control->get_midi_client_connection_num(instrument_name);
			client_found = true;
		}

		if (client_found)
		{			
			if (connect)
			{
				return mod_synthesizer->alsa_midi_system_control->connect_midi_clients(in_client, in_port, client_num, 0, use_index);
			}
			else
			{
				return mod_synthesizer->alsa_midi_system_control->disconnect_midi_clients(in_client, in_port, client_num, 0, use_index);
			}
		}
	}

	return -1;
}

int mod_synth_refresh_alsa_clients_data()
{
	int res = mod_synthesizer->alsa_midi_system_control->refresh_alsa_clients_data();

	/* Tests */
	//int num = mod_synthesizer->alsa_midi_system_control->get_midi_client_connection_num(_INSTRUMENT_NAME_FLUID_SYNTH_STR_KEY);
	//std::list<int> con_to;
	//std::list<std::string> names_list;

	// mod_synthesizer->alsa_midi_system_control->get_midi_client_connected_to_clients_numbers_list(num, &con_to);
	//mod_synthesizer->alsa_midi_system_control->get_midi_client_connected_to_clients_names_list(num, true, &names_list);
	/* Teset End*/

	return res;
}

int mod_synth_get_midi_client_connection_num(std::string instrument_name)
{
	return mod_synthesizer->alsa_midi_system_control->get_midi_client_connection_num(instrument_name);
}

int mod_synth_get_midi_input_client_id(string name, bool replace)
{
	return mod_synthesizer->alsa_midi_system_control->get_midi_input_client_id(name, replace);
}

int mod_synth_get_midi_client_connected_to_clients_names_list(int cln_num, bool replace,
															  std::list<std::string> *cln_lst)
{
	return mod_synthesizer->alsa_midi_system_control->get_midi_client_connected_to_clients_names_list(cln_num, replace,
																									  cln_lst);
}

int mod_synth_get_midi_client_connected_to_clients_numbers_list(int cln_num, std::list<int> *cln_lst)
{
	return mod_synthesizer->alsa_midi_system_control->get_midi_client_connected_to_clients_numbers_list(cln_num, cln_lst);
}

int mod_synth_set_instrument_active_midi_channels(std::string instrument_name, uint16_t active_midi_ch_mask)
{
	Instrument *instrument;

	instrument = mod_synthesizer->instruments_manager->get_instrument(instrument_name);
	if (instrument != NULL)
	{
		instrument->set_active_midi_channels(active_midi_ch_mask);

		return 0;
	}

	return -1;
}

uint16_t mod_synth_get_instrument_active_midi_channels(std::string instrument_name)
{
	Instrument *instrument;

	instrument = mod_synthesizer->instruments_manager->get_instrument(instrument_name);
	if (instrument != NULL)
	{
		return instrument->get_active_midi_channels();
	}

	return 0;
}

/******************************************************************
 *********************** JackAudio API **************************
 ******************************************************************/


int mod_synth_get_num_of_output_jack_clients()
{
	return mod_synthesizer->jack_connections->get_num_of_output_jack_clients();
}

std::string mod_synth_get_jack_output_client_name(int cln)
{
	return mod_synthesizer->jack_connections->get_jack_output_client_name(cln);
}

int mod_synth_get_num_of_jack_output_client_ports(int cln)
{
	return mod_synthesizer->jack_connections->get_num_of_jack_output_client_ports(cln);
}

std::string mod_synth_get_jack_output_client_port_name(int cln, int prt)
{
	return mod_synthesizer->jack_connections->get_jack_output_client_port_name(cln, prt);
}

int mod_synth_get_num_of_input_jack_clients()
{
	return mod_synthesizer->jack_connections->get_num_of_input_jack_clients();
}

std::string mod_synth_get_jack_input_client_name(int cln)
{
	return mod_synthesizer->jack_connections->get_jack_input_client_name(cln);
}

int mod_synth_get_num_of_jack_input_client_ports(int cln)
{
	return mod_synthesizer->jack_connections->get_num_of_jack_input_client_ports(cln);
}

std::string mod_synth_get_jack_input_client_port_name(int cln, int prt)
{
	return mod_synthesizer->jack_connections->get_jack_input_client_port_name(cln, prt);
}

int mod_synth_connect_jack_connection(
	std::string in_client_name,
	std::string in_client_port_name,
	std::string out_client_name,
	std::string out_client_port_name,
	bool connect)
{
	int res;
	s_jack_connection_t jack_connection;
	bool is_analog_synth = false;

	// All analog based instruments uses the AdjHeartSynth output
	std::string client_out_name = out_client_name;
	std:string client_port_out_name = out_client_port_name;
	
	if ((out_client_name == _INSTRUMENT_NAME_ANALOG_SYNTH_STR_KEY) ||
		(out_client_name == _INSTRUMENT_NAME_HAMMON_ORGAN_STR_KEY) ||
		(out_client_name == _INSTRUMENT_NAME_KARPLUS_STRONG_STRING_SYNTH_STR_KEY) ||
		(out_client_name == _INSTRUMENT_NAME_MSO_SYNTH_STR_KEY) ||
		(out_client_name == _INSTRUMENT_NAME_WAVEFORM_SYNTH_STR_KEY) ||
		(out_client_name == _INSTRUMENT_NAME_PAD_SYNTH_STR_KEY))
	{
		is_analog_synth = true;

		client_out_name = "AdjHeartSynth_out";
		
		if (out_client_port_name == "left")
		{
			client_port_out_name = "AdjHeartSynthL_out";
		}
		else if (out_client_port_name == "right")
		{
			client_port_out_name = "AdjHeartSynthR_out";
		}
	}
	
	
	if (connect)
	{
		res = mod_synthesizer->jack_connections->connect_jack_connection(
			in_client_name,																		  
			in_client_port_name, 
			client_out_name, 
			client_port_out_name);

		if (res == 0)
		{
			jack_connection.in_client_name = in_client_name;
			jack_connection.in_client_port_name = in_client_port_name;
			jack_connection.out_client_name = client_out_name;
			jack_connection.out_client_port_name = client_port_out_name;

			if (is_analog_synth)
			{
				if (out_client_port_name == "left")
				{
					mod_synthesizer->get_analog_synth()->set_analog_synth_left_jack_output_connection(
						jack_connection);
				}
				else if (out_client_port_name == "right")
				{
					mod_synthesizer->get_analog_synth()->set_analog_synth_right_jack_output_connection(
						jack_connection);
				}
			}
			else if (out_client_name == _INSTRUMENT_NAME_FLUID_SYNTH_STR_KEY)
			{
				if (out_client_port_name == "left")
				{
					mod_synthesizer->get_fluid_synth()->set_fluid_synth_left_jack_output_connection(
						jack_connection);
				}
				else if (out_client_port_name == "right")
				{
					mod_synthesizer->get_fluid_synth()->set_fluid_synth_right_jack_output_connection(
						jack_connection);
				}
			}
		}
	}
	else
	{
		// Disconnect
		res = mod_synthesizer->jack_connections->disconnect_jack_connection(
			in_client_name,
			in_client_port_name,
			client_out_name,
			client_port_out_name);

		if (res == 0)
		{
			jack_connection.in_client_name = "";
			jack_connection.in_client_port_name = "";
			jack_connection.out_client_name = "";
			jack_connection.out_client_port_name = "";

			if (out_client_port_name == "left")
			{
				mod_synthesizer->get_analog_synth()->set_analog_synth_left_jack_output_connection(
					jack_connection);
			}
			else if (out_client_port_name == "right")
			{
				mod_synthesizer->get_analog_synth()->set_analog_synth_right_jack_output_connection(
					jack_connection);
			}
		}
	}
	
	return res;
}

int mod_synth_refresh_jack_clients_data()
{
	return mod_synthesizer->jack_connections->refresh_jack_clients_data();
}

int mod_synth_get_jack_input_connections(std::string out_client_name, 
									std::string out_client_port_name,
									std::list<std::string> *outputs_list)
{
	return mod_synthesizer->jack_connections->get_connected_jack_input_connections(out_client_name,
											out_client_port_name,
											outputs_list);
}



/******************************************************************
 *********************** Modules Management API *******************
 ******************************************************************/

int mod_synth_add_module(string ins_name, Instrument *instrument)
{
	mod_synthesizer->instruments_manager->add_instrument(ins_name, instrument);

	return 0;
}

int mod_synth_remove_module(string ins_name)
{
	int client_number;
	list<int> connected_to_midi_clients_numbers_list;
	
	mod_synthesizer->instruments_manager->remove_instrument(ins_name);
	/* Disconnect midi in connections */
	mod_synth_refresh_alsa_clients_data();
	mod_synth_refresh_jack_clients_data();
	/* Get module Midi Input connections */
	client_number = mod_synth_get_midi_client_connection_num(ins_name);
	connected_to_midi_clients_numbers_list.clear();
	mod_synth_get_midi_client_connected_to_clients_numbers_list(client_number,
		&connected_to_midi_clients_numbers_list);

	for (int client_num : connected_to_midi_clients_numbers_list)
	{
		mod_synth_connect_midi_clients(ins_name, client_num, 0, false, false); // disconnect, use client num
	}
	

	return 0;
}

int mod_synth_add_active_instrument(en_instruments_ids_t mod)
{
	mod_synthesizer->instruments_manager->add_active_instrument(mod);
	
	return 0;
}

int mod_synth_remove_active_instrument(en_instruments_ids_t mod)
{
	mod_synthesizer->instruments_manager->remove_active_instrument(mod);
	
	return 0;
}

int mod_synth_allocate_midi_channel_synth(int ch, en_instruments_ids_t synth)
{
	return mod_synthesizer->instruments_manager->allocate_midi_channel_synth(ch, synth);
}

en_instruments_ids_t mod_synth_get_allocated_midi_channel_synth(int ch)
{
	return mod_synthesizer->instruments_manager->get_allocated_midi_channel_synth(ch);
}

void mod_synth_register_callback_wrapper_close_instrument_pannel_id(func_ptr_void_en_instruments_ids_t_t ptr)
{
	mod_synthesizer->instruments_manager->register_callback_close_instrument_pannel_id(ptr);
}

void mod_synth_register_callback_wrapper_close_instrument_pannel_name(func_ptr_void_string_t ptr)
{
	mod_synthesizer->instruments_manager->register_callback_close_instrument_pannel_name(ptr);
}

void mod_synth_register_callback_wrapper_open_instrument_pannel_name(func_ptr_void_string_t ptr)
{
	mod_synthesizer->instruments_manager->register_callback_open_instrument_pannel_name(ptr);
}

void mod_synth_register_callback_analog_selective_update(
    analog_synth_selective_update_callback_t callback)
{
	registered_analog_selective_update_callback = callback;
}

/**
 * @brief Trigger the registered callback (called from library code)
 * @param updateBitmap Bitmap indicating which components to update
 */
void mod_synth_trigger_analog_selective_update(uint32_t updateBitmap)
{
	if (registered_analog_selective_update_callback != NULL)
	{
		registered_analog_selective_update_callback(updateBitmap);
	}
}


/******************************************************************
 *********************** AdjSynth API **************************
 ******************************************************************/


func_ptr_void_int_t callback_ptr_set_osc1_unison_labales_callback = NULL;


void mod_synth_set_active_sketch(int ask)
{
	AdjSynth::get_instance()->set_active_sketch(ask);
}

int mod_synth_get_active_sketch()
{
	return AdjSynth::get_instance()->get_active_sketch();
}

int mod_synth_copy_sketch(int srcsk, int destsk)
{
	return AdjSynth::get_instance()->copy_sketch(srcsk, destsk);
}

void mod_synth_set_master_volume(int vol)
{
	AdjSynth::get_instance()->set_master_volume(vol);
	mod_synth_set_fluid_synth_volume(vol);
}

int mod_synth_get_master_volume()
{
	return AdjSynth::get_instance()->get_master_volume();
}

void mod_synth_set_lfos_sync_on_note_on_mode(int mode)
{
	AdjSynth::get_instance()->set_lfos_sync_on_note_on_mode(mode);
}

int mod_synth_get_lfos_sync_on_note_on_mode()
{
	return AdjSynth::get_instance()->get_lfos_sync_on_note_on_mode();
}

void mod_synth_set_midi_mapping_mode(int mode)
{
	AdjSynth::get_instance()->set_midi_mapping_mode(mode);
}

int mod_synth_get_midi_mapping_mode()
{
	return AdjSynth::get_instance()->get_midi_mapping_mode();
}

int mod_synth_set_preset_last_file_path(int preset_num, std::string path)
{
	if (preset_num < 0 || preset_num >= _MAX_NUM_OF_ANALOG_PRESET_INSTRUMENTS)
	{
		return -1; // Invalid preset number
	}
	
	return ModSynth::get_instance()->instrument_analog_synth_preset_manager->preset_instruments[preset_num]->set_preset_last_file_path(path);
}

std::string mod_synth_get_preset_last_file_path(int preset_num)
{
	return ModSynth::get_instance()->instrument_analog_synth_preset_manager->preset_instruments[preset_num]->get_preset_last_file_path();
}

int mod_synth_amp_event_int(int ampid, int eventid, int val)
{
	return AdjSynth::get_instance()->amp_event(
		ampid, eventid, val, 
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_audio_event_int(int audid, int eventid, int val)
{
	return AdjSynth::get_instance()->audio_event_int(
		audid, eventid, val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_audio_event_bool(int audid, int eventid, bool val)
{
	return AdjSynth::get_instance()->audio_event_bool(
		audid, eventid, val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_distortion_event_int(int distid, int eventid, int val)
{
	return AdjSynth::get_instance()->distortion_event_int(
		distid, eventid, val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_distortion_event_bool(int distid, int eventid, bool val)
{
	return AdjSynth::get_instance()->distortion_event_bool(
		distid, eventid, val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_band_equalizer_event(int beqid, int eventid, int val)
{
	return AdjSynth::get_instance()->band_equalizer_event(
		beqid, eventid, val,
		AdjSynth::get_instance()->get_active_common_params());
}

int mod_synth_filter_event_int(int filtid, int eventid, int val)
{
	return AdjSynth::get_instance()->filter_event(
		filtid, eventid, val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_kbd_event_int(int kbid, int eventid, int val)
{
	return AdjSynth::get_instance()->kbd_event_int(
		kbid, eventid, val,
		AdjSynth::get_instance()->get_active_preset_params());
}

int mod_synth_karplus_event_int(int karlplusid, int eventid, int val)
{
	return AdjSynth::get_instance()->karplus_event_int(
		karlplusid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_karplus_event_bool(int karlplusid, int eventid, bool val)
{
	return AdjSynth::get_instance()->karplus_event_bool(
		karlplusid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_modulator_event_int(int modid, int eventid, int val)
{
	return AdjSynth::get_instance()->modulator_event_int(
		modid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_mso_event_int(int msoid, int eventid, int val)
{
	return AdjSynth::get_instance()->mso_event_int(
		msoid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_mso_event_bool(int msoid, int eventid, bool val)
{
	return AdjSynth::get_instance()->mso_event_bool(
		msoid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_noise_event_int(int noiseid, int eventid, int val)
{
	return AdjSynth::get_instance()->noise_event_int(
		noiseid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_noise_event_bool(int noiseid, int eventid, bool val)
{
	return AdjSynth::get_instance()->noise_event_bool(
		noiseid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_pad_event_int(int padid, int eventid, int val)
{
	return AdjSynth::get_instance()->pad_event_int(
		padid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_pad_event_bool(int padid, int eventid, bool val)
{
	return AdjSynth::get_instance()->pad_event_bool(
		padid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_reverb_event_int(int revid, int eventid, int val)
{
	//return AdjSynth::get_instance()->reverb_event_int(
	//	revid,
	//	eventid,
	//	val,
	//	AdjSynth::get_instance()->get_active_common_params());
	
	return ModSynth::get_instance()->get_analog_reverberation()->api_settings_events_handler(
		revid,
		eventid,
		val,
		ModSynth::get_instance()->get_analog_reverberation()->active_settings_params);
}

int mod_synth_reverb_event_bool(int revid, int eventid, bool val)
{
	//return AdjSynth::get_instance()->reverb_event_bool(
	//	revid,
	//	eventid,
	//	val,
	//	AdjSynth::get_instance()->get_active_common_params());
	
	return ModSynth::get_instance()->get_analog_reverberation()->api_settings_events_handler(
		revid,
		eventid,
		val,
		ModSynth::get_instance()->get_analog_reverberation()->active_settings_params);
}

int mod_synth_vco_event_int(int vcoid, int eventid, int val)
{
	return AdjSynth::get_instance()->vco_event_int(
		vcoid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

int mod_synth_vco_event_bool(int vcoid, int eventid, bool val)
{
	return AdjSynth::get_instance()->vco_event_bool(
		vcoid,
		eventid,
		val,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
}

void mod_synth_enable_osc1() 
{
	AdjSynth::get_instance()->vco_event_bool(
		_OSC_1_EVENT,
		_OSC_ENABLE,
		_ENABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
	
	//mod_synth->synth_event_mapping(_OSC_1_EVENT, _OSC_ENABLE, 127);
}

void mod_synth_disable_osc1() 
{
	AdjSynth::get_instance()->vco_event_bool(
		_OSC_1_EVENT,
		_OSC_ENABLE,
		_DISABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch()); 
	
	//mod_synth->synth_event_mapping(_OSC_1_EVENT, _OSC_ENABLE, 0);
}

void mod_synth_enable_osc2() 
{
	AdjSynth::get_instance()->vco_event_bool(
		_OSC_2_EVENT,
		_OSC_ENABLE,
		_ENABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch()); 
	
	//mod_synth->synth_event_mapping(_OSC_2_EVENT, _OSC_ENABLE, 127);
}

void mod_synth_disable_osc2() 
{
	AdjSynth::get_instance()->vco_event_bool(
		_OSC_2_EVENT,
		_OSC_ENABLE,
		_DISABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());
	
	//mod_synth->synth_event_mapping(_OSC_1_EVENT, _OSC_ENABLE, 0);
}

void mod_synth_enable_noise() 
{
	AdjSynth::get_instance()->noise_event_bool(
		_NOISE_1_EVENT,
		_NOISE_ENABLE,
		_ENABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());

	//mod_synth->synth_event_mapping(_NOISE_1_EVENT, _NOISE_ENABLE, 127);
}

void mod_synth_disable_noise() 
{
	AdjSynth::get_instance()->noise_event_bool(
		_NOISE_1_EVENT,
		_NOISE_ENABLE,
		_DISABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());

	//mod_synth->synth_event_mapping(_NOISE_1_EVENT, _NOISE_ENABLE, 0);
}

void mod_synth_enable_karplus() 
{
	AdjSynth::get_instance()->karplus_event_bool(
		_KARPLUS_1_EVENT,
		_KARPLUS_STRONG_ENABLE,
		_ENABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());

	//mod_synth->synth_event_mapping(_KARPLUS_1_EVENT, _KARPLUS_STRONG_ENABLE, 127);
}

void mod_synth_disable_karplus() 
{
	AdjSynth::get_instance()->karplus_event_bool(
		_KARPLUS_1_EVENT,
		_KARPLUS_STRONG_ENABLE,
		_DISABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());

	//mod_synth->synth_event_mapping(_KARPLUS_1_EVENT, _KARPLUS_STRONG_ENABLE, 0);

}

void mod_synth_enable_mso() 
{
	AdjSynth::get_instance()->mso_event_bool(
		_MSO_1_EVENT,
		_MSO_ENABLE,
		_ENABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());

	//mod_synth->synth_event_mapping(_MSO_1_EVENT, _MSO_ENABLE, 127);
}

void mod_synth_disable_mso() 
{
	AdjSynth::get_instance()->mso_event_bool(
		_MSO_1_EVENT,
		_MSO_ENABLE,
		_DISABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());

	//mod_synth->synth_event_mapping(_MSO_1_EVENT, _MSO_ENABLE, 0);
}

void mod_synth_enable_pad_synth() 
{
	AdjSynth::get_instance()->pad_event_bool(
		_PAD_1_EVENT,
		_PAD_ENABLE,
		_ENABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());

	//mod_synth->synth_event_mapping(_PAD_1_EVENT, _PAD_ENABLE, 127);
}

void mod_synth_disable_pad_synth() 
{
	AdjSynth::get_instance()->pad_event_bool(
		_PAD_1_EVENT,
		_PAD_ENABLE,
		_DISABLE,
		AdjSynth::get_instance()->get_active_preset_params(),
		AdjSynth::get_instance()->get_active_sketch());

	//mod_synth->synth_event_mapping(_PAD_1_EVENT, _PAD_ENABLE, 0);
}

void mod_synth_panic_action()
{
	mod_synthesizer->synth_panic_action();

	mod_synthesizer->adj_synth->init_poly();
}

void mod_synth_adj_synt_panic_action()
{
	AdjSynth::get_instance()->synth_panic_action();
}

void mod_synth_set_keyboard_mapper_zone_octave_offset(int zone, int offset)
{
	if (zone == 0)
	{
		ModSynth::get_instance()->get_keyboard_mapper()->set_zone_1_transpose(offset + _OSC_DETUNE_MIN_OCTAVE);
	}
	else if (zone == 1)
	{
		ModSynth::get_instance()->get_keyboard_mapper()->set_zone_2_transpose(offset + _OSC_DETUNE_MIN_OCTAVE);	
	}
}

int mod_synth_get_keyboard_mapper_zone_octave_offset(int zone)
{
	if (zone == 0)
	{
		return ModSynth::get_instance()->get_keyboard_mapper()->get_zone_1_transpose() - _OSC_DETUNE_MIN_OCTAVE;
	}
	else if (zone == 1)
	{
		return ModSynth::get_instance()->get_keyboard_mapper()->get_zone_2_transpose() - _OSC_DETUNE_MIN_OCTAVE;
	}
	
	return -1;
}

void mod_synth_set_keyboard_mapper_zone_midi_channel(int zone, int midi_chan)
{
	if (zone == 0)
	{
		ModSynth::get_instance()->get_keyboard_mapper()->set_zone_1_midi_chan(midi_chan);
	}
	else if (zone == 1)
	{
		ModSynth::get_instance()->get_keyboard_mapper()->set_zone_2_midi_chan(midi_chan);	
	}
}

int mod_synth_get_keyboard_mapper_zone_midi_channel(int zone)
{
	if (zone == 0)
	{
		return ModSynth::get_instance()->get_keyboard_mapper()->get_zone_1_midi_chan();
	}
	else if (zone == 1)
	{
		return ModSynth::get_instance()->get_keyboard_mapper()->get_zone_2_midi_chan();
	}
	
	return -1;
}

void mod_synth_set_keyboard_mapper_bypass_on(bool bypass)
{
	ModSynth::get_instance()->get_keyboard_mapper()->set_bypass_on(bypass);
}

bool mod_synth_get_keyboard_mapper_bypass_on()
{
	return ModSynth::get_instance()->get_keyboard_mapper()->get_bypass_on();
}

void mod_synth_set_keyboard_mapper_split_point_note(int note)
{
	ModSynth::get_instance()->get_keyboard_mapper()->set_split_point_note(note);
}

int mod_synth_get_keyboard_mapper_split_point_note()
{
	return ModSynth::get_instance()->get_keyboard_mapper()->get_split_point_note();
}

void mod_synth_disable_pad_synth_instrument()
{
	
}

void mod_synth_enable_pad_synth_instrument()
{
	
}

// In patch.cpp
//int mod_synth_save_pad_synthesizer_preset_file(string file_path)
//{
//	
//}

//int mod_synth_load_pad_synthesizer_preset_file(string file_path)
//{
//	
//}


int mod_synth_get_pad_synth_active_env_mod_attack()
{
	return ModSynth::get_instance()->get_pad_synth()->get_int_parameter(
		_PAD_SYNTH_EVENT, _MOD_ADSR_ATTACK);
}

int mod_synth_get_pad_synth_active_env_mod_decay()
{
	return ModSynth::get_instance()->get_pad_synth()->get_int_parameter(
		_PAD_SYNTH_EVENT, _MOD_ADSR_DECAY);
}

int mod_synth_get_pad_synth_active_env_mod_sustain()
{
	return ModSynth::get_instance()->get_pad_synth()->get_int_parameter(
		_PAD_SYNTH_EVENT, _MOD_ADSR_SUSTAIN);
}

int mod_synth_get_pad_synth_active_env_mod_release()
{
	return ModSynth::get_instance()->get_pad_synth()->get_int_parameter(
		_PAD_SYNTH_EVENT, _MOD_ADSR_RELEASE);
}

int mod_synth_get_pad_synth_int_param(int paramid)
{
	return ModSynth::get_instance()->get_pad_synth()->get_int_parameter(
		_PAD_SYNTH_EVENT, paramid);
}

int mod_synth_get_mso_synth_int_param(int paramid)
{
	return ModSynth::get_instance()->get_mso_synth()->get_int_parameter(
		_MSO_SYNTH_EVENT,
		paramid);
}

float *mod_synth_get_pad_synth_base_harmony_profile()
{
	std::lock_guard<std::mutex> lock(pad_spectrum_mutex);
	
	return AdjSynth::get_instance()->synth_program[_PAD_SYNTH_PROGRAM_22]->synth_pad_creator->get_profile_data(); 
}

int mod_synth_get_pad_synth_base_harmony_profile_size()
{
	std::lock_guard<std::mutex> lock(pad_spectrum_mutex);
	
	return AdjSynth::get_instance()->synth_program[_PAD_SYNTH_PROGRAM_22]->synth_pad_creator->get_profile_size(); 
}

float *mod_synth_get_pad_synth_spectrum()
{
	std::lock_guard<std::mutex> lock(pad_spectrum_mutex);
	
	return AdjSynth::get_instance()->synth_program[_PAD_SYNTH_PROGRAM_22]->synth_pad_creator->get_spectrum_data();
}

int mod_synth_get_pad_synth_spectrum_size()
{
	std::lock_guard<std::mutex> lock(pad_spectrum_mutex);
	
	return AdjSynth::get_instance()->synth_program[_PAD_SYNTH_PROGRAM_22]->synth_pad_creator->get_spectrum_size();
}

int mod_synth_get_waveform_synth_int_param(int paramid)
{
	return ModSynth::get_instance()->get_waveform_synth()->get_int_parameter(
		_WAVEFORM_SYNTH_EVENT,
		paramid);
}

int mod_synth_pad_synth_event_int(int padid, int eventid, int val)
{
	// No need to call the instrument event handler since the pad synth is not a real instrument 
	// but rather a sound design tool, so we can directly call the AdjSynth event handler for it,
	// and point out the the PAD instrument MIDI program and associated settings.
	
	// TODO: implement also for the string synth and the hammon organ.
	
	// The Amp modulation controls
	if ((eventid == _MOD_LFO_RATE) || (eventid == _MOD_LFO_SYMMETRY) || (eventid == _MOD_LFO_WAVEFORM))
	{
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_1_EVENT,
			eventid,
			val,
			ModSynth::get_instance()->get_pad_synth()->active_settings_params,
			_PAD_SYNTH_PROGRAM_22);
	}
	else if ((eventid == _MOD_ADSR_ATTACK) || (eventid == _MOD_ADSR_DECAY) ||
		(eventid == _MOD_ADSR_SUSTAIN) || (eventid == _MOD_ADSR_RELEASE))
	{
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			eventid,
			val,
			ModSynth::get_instance()->get_pad_synth()->active_settings_params,
			_PAD_SYNTH_PROGRAM_22);
	}
	else 
	{
		return AdjSynth::get_instance()->pad_event_int(
			padid,
			eventid,
			val,
			ModSynth::get_instance()->get_pad_synth()->active_settings_params,
			_PAD_SYNTH_PROGRAM_22);
	}
	
	return -1;
}

// No need to call the instrument event handler since the waveform synth is not a real instrument 
// but rather a sound design tool, so we can directly call the AdjSynth event handler for it,
// and point out the the waveform instrument MIDI program and associated settings.
// Modulators related events are not part of the generic waveform synth events, so they are handled
// separately here, and not passed to the generic waveform synth event handler.
int mod_synth_waveform_synth_event_int(int msoid, int eventid, int val)
{
	int res = -1;
	
	if (msoid != _WAVEFORM_SYNTH_EVENT)
	{
		return -1;
	}

	switch (eventid)
	{
	case _WAVEFORM_SYNTH_ENABLE:
		return AdjSynth::get_instance()->vco_event_bool(
			_OSC_1_EVENT,
			_OSC_ENABLE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_DETUNE_OCTAVE:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_DETUNE_OCTAVE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_DETUNE_SEMITONES:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_DETUNE_SEMITONES,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_DETUNE_CENTS:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_DETUNE_CENTS,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER_SEND_1:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_FILTER_SEND_1,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER_SEND_2:

		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_FILTER_SEND_2,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_LFO_WAVEFORM:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_1_EVENT,
			_MOD_LFO_WAVEFORM,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_LFO_MODE:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_FREQ_MOD_LFO,
			val + _LFO_1,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_LFO_RATE:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_1_EVENT,
			_MOD_LFO_RATE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_LFO_SYMMETRY:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_1_EVENT,
			_MOD_LFO_SYMMETRY,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_LFO_LEVEL:
		res = AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_FREQ_MOD_LFO_LEVEL,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		
		res |= AdjSynth::get_instance()->update_program_voices_parameter(
			_WAVEFORM_SYNTH_PROGRAM_24,
			"adjsynth.osc1.freq_modulation_lfo_level");
		
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_ENV_A:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			_MOD_ADSR_ATTACK,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_ENV_D:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			_MOD_ADSR_DECAY,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_ENV_S:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			_MOD_ADSR_SUSTAIN,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_ENV_R:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			_MOD_ADSR_RELEASE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FREQ_MOD_ENV_LEVEL:
		res = AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_FREQ_MOD_ENV_LEVEL,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_WAVEFORM_SYNTH_PROGRAM_24,
			"adjsynth.osc1.freq_modulation_env_level");
		
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_LFO_WAVEFORM:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_2_EVENT,
			_MOD_LFO_WAVEFORM,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_LFO_MODE:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_AMP_MOD_LFO,
			val + _LFO_2, 
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_LFO_RATE:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_2_EVENT,
			_MOD_LFO_RATE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_LFO_SYMMETRY:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_2_EVENT,
			_MOD_LFO_SYMMETRY,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_LFO_LEVEL:
		
		res = AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_AMP_MOD_LFO_LEVEL,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		
		res |= AdjSynth::get_instance()->update_program_voices_parameter(
			_WAVEFORM_SYNTH_PROGRAM_24,
			"adjsynth.osc1.amp_modulation_lfo_level");
		
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_ENV_A:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_2_EVENT,
			_MOD_ADSR_ATTACK,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_ENV_D:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_2_EVENT,
			_MOD_ADSR_DECAY,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_ENV_S:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_2_EVENT,
			_MOD_ADSR_SUSTAIN,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_ENV_R:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_2_EVENT,
			_MOD_ADSR_RELEASE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_AMP_MOD_ENV_LEVEL:
		res = AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_AMP_MOD_ENV_LEVEL,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		
		res |=AdjSynth::get_instance()->update_program_voices_parameter(
			_WAVEFORM_SYNTH_PROGRAM_24,
			"adjsynth.osc1.amp_modulation_env_level");

		break;

	case _WAVEFORM_SYNTH_HARMONY_LEVEL_1:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_LEVEL_1,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_LEVEL_2:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_LEVEL_2,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_LEVEL_3:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_LEVEL_3,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_LEVEL_4:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_LEVEL_4,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_LEVEL_5:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_LEVEL_5,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_LEVEL_6:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_LEVEL_6,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_LEVEL_7:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_LEVEL_7,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_LEVEL_8:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_LEVEL_8,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_DETUNE:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_DETUNE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_HARMONY_DISTORTION:
		return AdjSynth::get_instance()->vco_event_int(
			_OSC_1_EVENT,
			_OSC_UNISON_DISTORTION,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_1_EVENT,
			_FILTER_FREQ,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_OCT:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_1_EVENT,
			_FILTER_OCT,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_Q:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_1_EVENT,
			_FILTER_Q,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	//case _WAVEFORM_SYNTH_FILTER1_KBD_FREQ:
	//	return AdjSynth::get_instance()->filter_event(
	//		_FILTER_1_EVENT,
	//		_FILTER_KBD_FREQ,
	//		val,
	//		ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
	//		_WAVEFORM_SYNTH_PROGRAM_24);
	//	break;

	case _WAVEFORM_SYNTH_FILTER1_KBD_TRACK:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_1_EVENT,
			_FILTER_KBD_TRACK,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_BAND:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_1_EVENT,
			_FILTER_BAND,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_WAVEFORM:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_3_EVENT,
			_MOD_LFO_WAVEFORM,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_MODE:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_1_EVENT,
			_FILTER_FREQ_MOD_LFO,
			val + _LFO_3, 
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_RATE:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_3_EVENT,
			_MOD_LFO_RATE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_SYMMETRY:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_3_EVENT,
			_MOD_LFO_SYMMETRY,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_LFO_LEVEL:
		res = AdjSynth::get_instance()->filter_event(
			_FILTER_1_EVENT,
			_FILTER_FREQ_MOD_LFO_LEVEL,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		
		res |= AdjSynth::get_instance()->update_program_voices_parameter(
			_WAVEFORM_SYNTH_PROGRAM_24,
			"adjsynth.filter1.freq_modulation_lfo_level");
		
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_A:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_3_EVENT,
			_MOD_ADSR_ATTACK,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_D:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_3_EVENT,
			_MOD_ADSR_DECAY,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_S:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_3_EVENT,
			_MOD_ADSR_SUSTAIN,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_R:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_3_EVENT,
			_MOD_ADSR_RELEASE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER1_FREQ_MOD_ENV_LEVEL:
		res = AdjSynth::get_instance()->filter_event(
			_FILTER_1_EVENT,
			_FILTER_FREQ_MOD_ENV_LEVEL,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		
		res |= AdjSynth::get_instance()->update_program_voices_parameter(
			_WAVEFORM_SYNTH_PROGRAM_24,
			"adjsynth.filter1.freq_modulation_env_level");
		
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_2_EVENT,
			_FILTER_FREQ,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_OCT:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_2_EVENT,
			_FILTER_OCT,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_Q:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_2_EVENT,
			_FILTER_Q,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	//case _WAVEFORM_SYNTH_FILTER2_KBD_FREQ:
	//	return AdjSynth::get_instance()->filter_event(
	//		_FILTER_2_EVENT,
	//		_FILTER_KBD_FREQ,
	//		val,
	//		ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
	//		_WAVEFORM_SYNTH_PROGRAM_24);
	//	break;

	case _WAVEFORM_SYNTH_FILTER2_KBD_TRACK:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_2_EVENT,
			_FILTER_KBD_TRACK,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_BAND:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_2_EVENT,
			_FILTER_BAND,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_WAVEFORM:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_4_EVENT,
			_MOD_LFO_WAVEFORM,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_MODE:
		return AdjSynth::get_instance()->filter_event(
			_FILTER_2_EVENT,
			_FILTER_FREQ_MOD_LFO,
			val + _LFO_4, 
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_RATE:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_4_EVENT,
			_MOD_LFO_RATE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_SYMMETRY:
		return AdjSynth::get_instance()->modulator_event_int(
			_LFO_4_EVENT,
			_MOD_LFO_SYMMETRY,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_LFO_LEVEL:
		res = AdjSynth::get_instance()->filter_event(
			_FILTER_2_EVENT,
			_FILTER_FREQ_MOD_LFO_LEVEL,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		
		res |= AdjSynth::get_instance()->update_program_voices_parameter(
			_WAVEFORM_SYNTH_PROGRAM_24,
			"adjsynth.filter2.freq_modulation_lfo_level");
		
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_A:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_4_EVENT,
			_MOD_ADSR_ATTACK,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_D:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_4_EVENT,
			_MOD_ADSR_DECAY,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_S:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_4_EVENT,
			_MOD_ADSR_SUSTAIN,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_R:
		return AdjSynth::get_instance()->modulator_event_int(
			_ENV_4_EVENT,
			_MOD_ADSR_RELEASE,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		break;

	case _WAVEFORM_SYNTH_FILTER2_FREQ_MOD_ENV_LEVEL:
		res = AdjSynth::get_instance()->filter_event(
			_FILTER_2_EVENT,
			_FILTER_FREQ_MOD_ENV_LEVEL,
			val,
			ModSynth::get_instance()->get_waveform_synth()->active_settings_params,
			_WAVEFORM_SYNTH_PROGRAM_24);
		
		res |= AdjSynth::get_instance()->update_program_voices_parameter(
			_WAVEFORM_SYNTH_PROGRAM_24,
			"adjsynth.filter2.freq_modulation_env_level");
		
		break;
	}

	return res;
}

float *mod_synth_get_mso_morphed_synth_lookup_table()
{
	return AdjSynth::get_instance()->synth_program[_MSO_SYNTH_PROGRAM_23]->mso_wtab->morphed_waveform_tab->get_wtab_ptr(); 
	//programsMsoLUT[0]->morphedWaveformLut->getLUTptr(); }
}

// No need to call the instrument event handler since the mso synth is not a real instrument 
// but rather a sound design tool, so we can directly call the AdjSynth event handler for it,
// and point out the the MSO instrument MIDI program and associated settings.
// Modulators related events are not part of the generic MSO synth events, so they are handled
// separately here, and not passed to the generic MSO synth event handler.
int mod_synth_mso_synth_event_int(int msoid, int eventid, int val)
{
	if (msoid != _MSO_SYNTH_EVENT)
	{
		return -1;
	}
	
	if (eventid == _MSO_AMP_MOD_ENV_ATTACK) 
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			_MOD_ADSR_ATTACK,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23, "adjsynth.env_1.attack");
	}
	else if (eventid == _MSO_AMP_MOD_ENV_DECAY)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			_MOD_ADSR_DECAY,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_1.decay");
	}
	else if (eventid == _MSO_AMP_MOD_ENV_SUSTAIN)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			_MOD_ADSR_SUSTAIN,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_1.sustain");
	}
	else if (eventid == _MSO_AMP_MOD_ENV_RELEASE)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_1_EVENT,
			_MOD_ADSR_RELEASE,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_1.release");
	}
	else if (eventid == _MSO_AMP_MOD_LFO_RATE)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_1_EVENT,
			_MOD_LFO_RATE,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_1.rate");
	}
	else if (eventid == _MSO_AMP_MOD_LFO_SYMMETRY)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_1_EVENT,
			_MOD_LFO_SYMMETRY,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_1.symmetry");
	}
	else if (eventid == _MSO_AMP_MOD_LFO_WAVEFORM)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_1_EVENT,
			_MOD_LFO_WAVEFORM,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_1.waveform");
	}
	else if (eventid == _MSO_SYM_MOD_ENV_ATTACK) 
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_2_EVENT,
			_MOD_ADSR_ATTACK,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_2.attack");
	}
	else if (eventid == _MSO_SYM_MOD_ENV_DECAY)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_2_EVENT,
			_MOD_ADSR_DECAY,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_2.decay");
	}
	else if (eventid == _MSO_SYM_MOD_ENV_SUSTAIN)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_2_EVENT,
			_MOD_ADSR_SUSTAIN,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_2.sustain");
	}
	else if (eventid == _MSO_SYM_MOD_ENV_RELEASE)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_2_EVENT,
			_MOD_ADSR_RELEASE,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_2.release");
	}
	else if (eventid == _MSO_SYM_MOD_LFO_RATE)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_2_EVENT,
			_MOD_LFO_RATE,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_2.rate");
	}
	else if (eventid == _MSO_SYM_MOD_LFO_SYMMETRY)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_2_EVENT,
			_MOD_LFO_SYMMETRY,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_2.symmetry");
	}
	else if (eventid == _MSO_SYM_MOD_LFO_WAVEFORM)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_2_EVENT,
			_MOD_LFO_WAVEFORM,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_2.waveform");	
	}
	else if (eventid == _MSO_FREQ_MOD_ENV_ATTACK) 
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_3_EVENT,
			_MOD_ADSR_ATTACK,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_3.attack");
	}
	else if (eventid == _MSO_FREQ_MOD_ENV_DECAY)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_3_EVENT,
			_MOD_ADSR_DECAY,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_3.decay");
	}
	else if (eventid == _MSO_FREQ_MOD_ENV_SUSTAIN)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_3_EVENT,
			_MOD_ADSR_SUSTAIN,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_3.sustain");
	}
	else if (eventid == _MSO_FREQ_MOD_ENV_RELEASE)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_3_EVENT,
			_MOD_ADSR_RELEASE,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_3.release");
	}
	else if (eventid == _MSO_FREQ_MOD_LFO_RATE)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_3_EVENT,
			_MOD_LFO_RATE,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_3.rate");
	}
	else if (eventid == _MSO_FREQ_MOD_LFO_SYMMETRY)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_3_EVENT,
			_MOD_LFO_SYMMETRY,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_3.symmetry");
	}
	else if (eventid == _MSO_FREQ_MOD_LFO_WAVEFORM)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_3_EVENT,
			_MOD_LFO_WAVEFORM,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_3.waveform");
	}
	else if (eventid == _FILTER_FREQ)
	{
		AdjSynth::get_instance()->filter_event
				(_FILTER_1_EVENT,
				_FILTER_FREQ,
				val,
				ModSynth::get_instance()->get_mso_synth()->active_settings_params,
				_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23, 
			"adjsynth.filter1.frequency");
	}
	else if (eventid == _FILTER_Q)
	{
		AdjSynth::get_instance()->filter_event
				(_FILTER_1_EVENT,
			_FILTER_Q,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23, 
			"adjsynth.filter1.q");
	}
	else if (eventid == _FILTER_OCT)
	{
		AdjSynth::get_instance()->filter_event
				(_FILTER_1_EVENT,
			_FILTER_OCT,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23, 
			"adjsynth.filter1.oct");
	}
	else if (eventid == _FILTER_KBD_TRACK)
	{
		AdjSynth::get_instance()->filter_event
				(_FILTER_1_EVENT,
			_FILTER_KBD_TRACK,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23, 
			"adjsynth.filter1.keyboard_track");
	}
	else if (eventid == _FILTER_BAND)
	{
		AdjSynth::get_instance()->filter_event
				(_FILTER_1_EVENT,
			_FILTER_BAND,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23, 
			"adjsynth.filter1.band");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_LFO_LEVEL)
	{
		AdjSynth::get_instance()->filter_event
				(_FILTER_1_EVENT,
			_FILTER_FREQ_MOD_LFO_LEVEL,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23, 
			"adjsynth.filter1.freq_modulation_lfo_level");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_LFO_WAVEFORM)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_4_EVENT,
			_MOD_LFO_WAVEFORM,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_4.waveform");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_LFO_RATE)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_4_EVENT,
			_MOD_LFO_RATE,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_4.rate");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_LFO_SYMMETRY)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_LFO_4_EVENT,
			_MOD_LFO_SYMMETRY,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.lfo_4.symmetry");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_ENV_LEVEL)
	{
		AdjSynth::get_instance()->filter_event
				(_FILTER_1_EVENT,
			_FILTER_FREQ_MOD_ENV_LEVEL,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23, 
			"adjsynth.filter1.freq_modulation_env_level");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_ENV_ATTACK)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_4_EVENT,
			_MOD_ADSR_ATTACK,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_4.attack");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_ENV_DECAY)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_4_EVENT,
			_MOD_ADSR_DECAY,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_4.decay");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_ENV_SUSTAIN)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_4_EVENT,
			_MOD_ADSR_SUSTAIN,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_4.sustain");
	}
	else if (eventid == _MSO_FILTER_FREQ_MOD_ENV_RELEASE)
	{
		AdjSynth::get_instance()->modulator_event_int(
			_ENV_4_EVENT,
			_MOD_ADSR_RELEASE,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
		
		AdjSynth::get_instance()->update_program_voices_parameter(
			_MSO_SYNTH_PROGRAM_23,
			"adjsynth.env_4.release");
	}
	else
	{
		// All the rest are generic MSO synth evens.
		return AdjSynth::get_instance()->mso_event_int(
		msoid,
			eventid,
			val,
			ModSynth::get_instance()->get_mso_synth()->active_settings_params,
			_MSO_SYNTH_PROGRAM_23);
	}
	
	return -1;
	
}

float *mod_synth_get_mso_synth_morphed_lookup_table()
{
	return AdjSynth::get_instance()->synth_program[_MSO_SYNTH_PROGRAM_23]->mso_wtab->morphed_waveform_tab->get_wtab_ptr(); 
}



void mod_synth_register_set_osc_1_unison_mode_callback(func_ptr_void_int_t ptr)
{
	callback_ptr_set_osc1_unison_labales_callback = ptr;
}

void mod_synth_callback_set_osc_1_unison_mode(int mode)
{
	if (callback_ptr_set_osc1_unison_labales_callback)
	{
		(*callback_ptr_set_osc1_unison_labales_callback)(mode);
	}
}

float *mod_synth_get_pad_base_harmony_profile() 
{
	std::lock_guard<std::mutex> lock(pad_spectrum_mutex);
	
	return AdjSynth::get_instance()->synth_program[mod_synth_get_active_sketch()]->synth_pad_creator->get_profile_data(); 
}

int mod_synth_get_pad_base_harmony_profile_size() 
{
	std::lock_guard<std::mutex> lock(pad_spectrum_mutex);
	
	return AdjSynth::get_instance()->synth_program[mod_synth_get_active_sketch()]->synth_pad_creator->get_profile_size();
}

float *mod_synth_get_pad_spectrum()  
{
	std::lock_guard<std::mutex> lock(pad_spectrum_mutex);
	
	return AdjSynth::get_instance()->synth_program[mod_synth_get_active_sketch()]->synth_pad_creator->get_spectrum_data();
}

int mod_synth_get_pad_spectrum_size() 
{
	std::lock_guard<std::mutex> lock(pad_spectrum_mutex);
	
	return AdjSynth::get_instance()->synth_program[mod_synth_get_active_sketch()]->synth_pad_creator->get_spectrum_size();
}



void mod_synth_activate_callback_update_ui(func_ptr_void_void_t ptr)
{
	//if (callback_ptr_update_ui != NULL)
	//{
	//	callback_ptr_update_ui();
	//}
}

void mod_synth_register_callback_update_ui(func_ptr_void_void_t ptr)
{
	//callback_ptr_update_ui = ptr;
}





/******************************************************************
 *********************** FLUID SYNTH API **************************
 ******************************************************************/

void mod_synth_set_fluid_synth_volume(int vol)
{
	//mod_synthesizer->get_fluid_synth()->set_volume(vol);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_VOLUME,
		vol,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_reverb_room_size(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_reverb_room_size(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_REVERB_ROOM_SIZE,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_reverb_damp(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_reverb_damp(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_REVERB_DAMP,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_reverb_width(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_reverb_width(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_REVERB_WIDTH,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_reverb_level(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_reverb_level(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_REVERB_LEVEL,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_chorus_number(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_chorus_number(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_CHORUS_NUMBER,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_chorus_level(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_chorus_level(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_CHORUS_LEVEL,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_chorus_speed(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_chorus_speed(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_CHORUS_SPEED,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_chorus_depth(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_chorus_depth(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_CHORUS_DEPTH,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_chorus_waveform(int val)
{
	//mod_synthesizer->get_fluid_synth()->set_chorus_waveform(val);
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_CHORUS_WAVEFORM,
		val,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_enable_reverb()
{
	//mod_synthesizer->get_fluid_synth()->enable_reverb();
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_REVERB_ENABLE,
		true,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_disable_reverb()
{
	//mod_synthesizer->get_fluid_synth()->disable_reverb();
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_REVERB_ENABLE,
		false,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_enable_chorus()
{
	//mod_synthesizer->get_fluid_synth()->enable_chorus();
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_CHORUS_ENABLE,
		true,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

void mod_synth_set_fluid_synth_disable_chorus()
{
	//mod_synthesizer->get_fluid_synth()->disable_chorus();
	mod_synthesizer->get_fluid_synth()->api_settings_events_handler(
		_FLUID_SYNTH_1_EVENT,
		_FLUID_SYNTH_CHORUS_ENABLE,
		false,
		mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_active_settings_parameters());
}

int mod_synth_get_active_fluid_synth_volume()
{
	fluid_res_t res = 0;

	_settings_float_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_float_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.volume", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}

	// 0-1.0 -> 0-200
	return (int)(param.value * 200.0);
}

int mod_synth_get_active_fluid_synth_reverb_room_size()
{
	fluid_res_t res = 0;

	_settings_float_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_float_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.reverb.room-size", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0-1.0 -> 0-120
	return (int)(param.value * 120.0);
}

int mod_synth_get_active_fluid_synth_reverb_damp()
{
	fluid_res_t res = 0;
	_settings_float_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_float_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.reverb.damp", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0-1.0 -> 0-100
	return (int)(param.value * 100);
}

int mod_synth_get_active_fluid_synth_reverb_width()
{
	fluid_res_t res = 0;
	_settings_float_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_float_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.reverb.width", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0-1.0 -> 0-100
	return (int)(param.value * 100);
}

int mod_synth_get_active_fluid_synth_reverb_level()
{
	fluid_res_t res = 0;
	_settings_float_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_float_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.reverb.level", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0-1.0 -> 0-100
	return (int)(param.value * 100);
}

int mod_synth_get_active_fluid_synth_chorus_number()
{
	fluid_res_t res = 0;
	_settings_int_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_int_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.chorus.nr", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0-99
	return param.value;
}

int mod_synth_get_active_fluid_synth_chorus_level()
{
	fluid_res_t res = 0;
	_settings_float_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_float_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.chorus.level", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0-10.0 -> 0-100
	return (int)(param.value * 10);
}

int mod_synth_get_active_fluid_synth_chorus_speed()
{
	fluid_res_t res = 0;
	_settings_float_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_float_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.chorus.speed", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0.29-5.0 -> 29-500
	return (int)(param.value * 100);
}

int mod_synth_get_active_fluid_synth_chorus_depth()
{
	fluid_res_t res = 0;
	_settings_float_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_float_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.chorus.depth", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0-21.0 -> 0-210
	return (int)(param.value * 10);
}

int mod_synth_get_active_fluid_synth_chorus_waveform()
{
	fluid_res_t res = 0;
	_settings_int_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_int_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.chorus.waveform", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}
	// 0, 1
	return param.value;
}

bool mod_synth_get_active_fluid_synth_reverb_activation_state()
{
	fluid_res_t res = 0;
	_settings_bool_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_bool_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.reverb.active", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return false;
	}

	return param.value;
}

bool mod_synth_get_active_fluid_synth_chorus_activation_state()
{
	fluid_res_t res = 0;
	_settings_bool_param_t param;

	res = mod_synthesizer->get_fluid_synth()->instrument_settings_manager->get_bool_param(
		mod_synthesizer->get_fluid_synth()->active_settings_params, 
		"fluid.synth.chorus.active", &param);
	if (res != _SETTINGS_KEY_FOUND)
	{
		return _SETTINGS_FAILED;
	}

	return param.value;
}

void mod_synth_set_fluid_synth_soundfont(string path)
{
	mod_synthesizer->get_fluid_synth()->set_soundfont(path);
}

void mod_synth_load_and_set_fluid_synth_soundfont(string path)
{
	mod_synthesizer->get_fluid_synth()->load_and_set_fluid_synth_soundfont(path);
}

int mod_synth_set_fluid_synth_select_program(int chan,
											 unsigned int sfid,
											 unsigned int bank,
											 unsigned int program)
{
	mod_synthesizer->get_fluid_synth()->select_program(chan, sfid, bank, program);

	return 0;
}

int mod_synth_set_fluid_synth_program_select(int chan,
											 unsigned int sfid,
											 unsigned int bank,
											 unsigned int program)
{
	return mod_synthesizer->get_fluid_synth()->set_fluid_synth_program_select(chan, sfid, bank, program);
}

int mod_synth_collect_fluid_synth_preset_parms(_settings_params_t *params)
{
	return mod_synthesizer->get_fluid_synth()->collect_fluid_synth_settings_parms(params);
}

int mod_synth_save_fluid_synth_preset_file(string path)
{
	return mod_synthesizer->get_fluid_synth()->save_instrument_active_settings(path, "fluid-synth-preset");
}

int mod_synth_open_fluid_synth_preset_file(string path, int preset_num){

	int res;

	mod_synthesizer->get_fluid_synth()->open_fluid_synth_preset_file(
		path,
		mod_synthesizer->get_fluid_synth()->active_settings_params,
		&mod_synthesizer->get_fluid_synth()->presets_summary_str[preset_num]);

	mod_synthesizer->get_fluid_synth()->generate_fluid_synth_prest_summary(
		&mod_synthesizer->get_fluid_synth()->channels_presets[preset_num][0],
		&mod_synthesizer->get_fluid_synth()->presets_summary_str[preset_num]);
}

std::string mod_synth_get_fluid_synth_soundfont_id_name(int sfid)
{
	return mod_synthesizer->get_fluid_synth()->get_fluid_synth_interface()->get_fluid_synth_soundfont_id_name(sfid);
}

int mod_synth_get_fluid_synth_loaded_soundfonts_presets(std::vector<_soundfont_presets_data_t> *presets)
{
	return mod_synthesizer->get_fluid_synth()->get_fluid_synth_interface()->get_fluid_synth_loaded_sound_fonts_presets(presets);
}

int mod_synth_get_fluid_synth_channel_bank(int chan)
{
	return mod_synthesizer->get_fluid_synth()->get_fluid_synth_channel_bank(chan);
}

int mod_synth_get_fluid_synth_channel_program(int chan)
{
	return mod_synthesizer->get_fluid_synth()->get_fluid_synth_interface()->get_fluid_synth_channel_program(chan);
}

std::string mod_synth_get_fluid_synth_channel_preset_name(int chan)
{
	return mod_synthesizer->get_fluid_synth()->get_fluid_synth_interface()->get_fluid_synth_channel_preset_name(chan);
}

int mod_synth_get_fluid_synth_channel_sfont_id(int chan)
{
	return mod_synthesizer->get_fluid_synth()->get_fluid_synth_interface()->get_fluid_synth_channel_sfont_id(chan);
}

std::string mod_synth_get_fluid_synth_channel_preset_soundfont_name(int chan)
{
	return mod_synthesizer->get_fluid_synth()->get_fluid_synth_interface()->get_fluid_synth_channel_preset_soundfont_name(chan);
}

/* Settings Files Handling */

int mod_synth_save_fluid_synth_settings_file(string path)
{
	return mod_synthesizer->get_fluid_synth()->save_instrument_active_settings(path, "fluid-synth-preset");
}

int mod_synth_open_fluid_synth_settings_file(string path)
{
	return mod_synthesizer->get_fluid_synth()->open_fluid_synth_settings_file(path);
}

int mod_synth_set_hammond_organ_param_value(int mod_id, int param_id, int value)
{ 
	if (mod_id != _HAMMOND_ORGAN_EVENT)
	{
		return -1;
	}
	
	switch (param_id)
	{
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_1:
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_2:
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_3:
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_4:
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_5:
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_6:
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_7:
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_8:
		case _HAMMOND_ORGAN_DRAWBAR_LEVEL_9:
		
		if (value < _HAMMOND_ORGAN_DRAWBAR_LEVEL_MIN || value > _HAMMOND_ORGAN_DRAWBAR_LEVEL_MAX)
		{
			return -1;
		}
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			param_id,  
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
		case _HAMMOND_ORGAN_DETUNE_OCTAVE:
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_DETUNE_OCTAVE,
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
		case _HAMMOND_ORGAN_DETUNE_SEMITONES:
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_DETUNE_SEMITONES,
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
		case _HAMMOND_ORGAN_DETUNE_CENTS:
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_DETUNE_CENTS,
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
	case _HAMMOND_ORGAN_SQUARE_WAVE_ENABLE:
		
		bool en;
		
		if (value == 1)
		{
			en = true;
		}
		else
		{
			en = false;
		}
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_SQUARE_WAVE_ENABLE,
			en,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
	case _HAMMOND_ORGAN_PERCUSSION_MODE:
		
		if (value < _HAMMOND_ORGAN_PERCUSION_MODE_OFF || value > _HAMMOND_ORGAN_PERCUSION_MODE_3RD_NORM_FAST)
		{
			return -1;
		}
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_PERCUSSION_MODE,
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
	case _HAMMOND_ORGAN_LESLIE_SPEED:
		
		if (value < 0 || value > 100)
		{
			return -1;
		}
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_LESLIE_SPEED,
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
	case _HAMMOND_ORGAN_LESLIE_LEVEL:
		
		if (value < 0 || value > 100)
		{
			return -1;
		}
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_LESLIE_LEVEL,
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
	case _HAMMOND_ORGAN_SEND_FILTER_1:
		
		if (value < 0 || value > 100)
		{
			return -1;
		}
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_SEND_FILTER_1,
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
	case _HAMMOND_ORGAN_SEND_FILTER_2:
		
		if (value < 0 || value > 100)
		{
			return -1;
		}
		
		ModSynth::get_instance()->get_hammond_organ()->events_handler(
			_HAMMOND_ORGAN_EVENT,
			_HAMMOND_ORGAN_SEND_FILTER_2,
			value,
			ModSynth::get_instance()->get_hammond_organ()->active_settings_params,
			_HAMMOND_ORGAN_PROGRAM_20);
		
		break;
		
	default:
		return -1;
		
	}
	
	return 0;	
}
int mod_synth_get_hammond_organ_param_value(int mod_id, int param_id)
{
	if (mod_id != _HAMMOND_ORGAN_EVENT)
	{
		return -1;
	}
	
	bool en;
	
	switch (param_id)
	{
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_1:
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_2:
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_3:
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_4:
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_5:
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_6:
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_7:
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_8:
	case _HAMMOND_ORGAN_DRAWBAR_LEVEL_9:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_drawbar_level(param_id - _HAMMOND_ORGAN_DRAWBAR_LEVEL_1 + 1); // 1-9 for 9 drawbars
		
	case _HAMMOND_ORGAN_DETUNE_OCTAVE:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_octave_detune();
		
	case _HAMMOND_ORGAN_DETUNE_SEMITONES:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_semitones_detune();
		
	case _HAMMOND_ORGAN_DETUNE_CENTS:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_cents_detune();
		
	case _HAMMOND_ORGAN_SQUARE_WAVE_ENABLE:
		
		en = ModSynth::get_instance()->get_hammond_organ()->get_square_wave_enable();
		
		if (en)
		{
			return 1;
		}
		else
		{
			return 0;
		}
		
		break;
		
	case _HAMMOND_ORGAN_PERCUSSION_MODE:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_percussion_mode();
		
	case _HAMMOND_ORGAN_LESLIE_SPEED:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_leslie_speed();
		
	case _HAMMOND_ORGAN_LESLIE_LEVEL:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_leslie_level();
		
	case _HAMMOND_ORGAN_SEND_FILTER_1:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_send_filter_1();
		
	case _HAMMOND_ORGAN_SEND_FILTER_2:
		
		return ModSynth::get_instance()->get_hammond_organ()->get_send_filter_2();
		
	default:
		return -1;
		
	}
	
	return 0;
}

int mod_synth_set_string_synth_param_value(int mod_id, int param_id, int value)
{
	return ModSynth::get_instance()->get_string_synth()->events_handler(
		mod_id, param_id, value, ModSynth::get_instance()->get_string_synth()->active_settings_params, 
		_STRING_SYNTH_PROGRAM_21);
}

int mod_synth_get_string_synth_param_value(int mod_id, int param_id)
{
	return ModSynth::get_instance()->get_string_synth()->get_param_value(param_id);
}

int mod_synth_save_adj_synth_preset_file(string path)
{
	return mod_synthesizer->save_adj_synth_preset_file(path);
}

int mod_synth_open_adj_synth_preset_file(std::string path)
{
	return mod_synthesizer->open_adj_synth_preset_file(path);
}

int mod_synth_save_midi_mixer_preset_file(string path)
{
	return mod_synthesizer->get_midi_mixer()->save_instrument_active_settings(path, "midi-mixer-preset");
}

int mod_synth_save_analog_reverberation_preset_file(string path)
{
	return mod_synthesizer->get_analog_reverberation()->save_instrument_active_settings(path, "analog-reverb-preset");
}

int mod_synth_save_hammond_organ_preset_file(string path)
{
	return mod_synthesizer->get_hammond_organ()->save_instrument_active_settings(path, "hammond-organ-preset");
}

int mod_synth_save_string_synth_preset_file(string path)
{
	return mod_synthesizer->get_string_synth()->save_instrument_active_settings(path, "string-synth-preset");
}

int mod_synth_save_pad_synth_preset_file(string path)
{
	return mod_synthesizer->get_pad_synth()->save_instrument_active_settings(path, "pad-synthesizer-preset");
}

int mod_synth_save_mso_synth_preset_file(string path)
{
	return mod_synthesizer->get_mso_synth()->save_instrument_active_settings(path, "mso-synthesizer-preset");
}

int mod_synth_save_waveform_synth_preset_file(string path)
{
	return mod_synthesizer->get_waveform_synth()->save_instrument_active_settings(path, "waveform-synthesizer-preset");
}

std::string mod_synth_get_program_patch_name(int prog)
{
	
}

int mod_synth_save_adj_synth_settings_file(string path)
{
	
}

int mod_synth_open_adj_synth_settings_file(std::string path)
{
	
}

int mod_synth_save_mod_synth_general_settings_file(string path)
{
	
}

int mod_synth_open_mod_synth_general_settings_file(std::string path)
{
	
}

int mod_synth_save_mod_synth_preset_file(string path)
{
	
}

int mod_synth_open_mod_synth_preset_file(std::string path, int presetNum)
{
	
}

void mod_synth_set_mod_synth_active_preset_num(int presetNum)
{
	
}

int mod_synth_get_mod_synth_active_preset_num()
{
	
}

string *mod_synth_get_preset_summary_string(int presetNum)
{
	
}

/* Utils */
float mod_synth_log_scale_100_float(float min, float max, float base, int val)
{
	return Utils::calc_log_scale_100_float(min, max, base, val);
}

int mod_synth_log_scale_100_int(int min, int max, int base, int val)
{
	return Utils::calc_log_scale_100_float(min, max, base, val);
}



/* UI Callback Functions Registration */

void mod_synth_fluid_synth_register_ui_update_callback(func_ptr_void_void_t ptr)
{
	mod_synthesizer->get_fluid_synth()->register_ui_update_callback(ptr);
}

void mod_synth_fluid_synth_activate_ui_update_callback()
{
	mod_synthesizer->get_fluid_synth()->activate_ui_update_callback();
}

void mod_synth_fluid_synth_register_callback_update_preset_text(func_ptr_void_string_t ptr)
{
	mod_synthesizer->get_fluid_synth()->register_callback_update_preset_text(ptr);
}

void mod_synth_fluid_synth_activate_ui_update_preset_text_callback(std::string text)
{
	mod_synthesizer->get_fluid_synth()->activate_ui_update_preset_text_callback(text);
}

void mod_synth_fluid_synth_set_active_preset(int preset_num)
{
	if ((preset_num >= 0) && (preset_num < _NUM_OF_FLUID_PRESETS))
	{
		mod_synthesizer->get_fluid_synth()->set_active_preset(preset_num);

		mod_synth_fluid_synth_activate_ui_update_callback();
	}
}

int mod_synth_fluid_synth_get_active_preset()
{
	return mod_synthesizer->get_fluid_synth()->active_preset;
}

/******************************************************************
 *********************** MIDI Player API **************************
 ******************************************************************/

int mod_synth_open_midi_file(std::string path)
{
	return mod_synthesizer->get_midi_player()->init_new_file(path);
}

void mod_synth_midi_player_play()
{
	mod_synthesizer->get_midi_player()->play();
}

void mod_synth_midi_player_pause()
{
	mod_synthesizer->get_midi_player()->pause();
}

void mod_synth_midi_player_stop()
{
	mod_synthesizer->get_midi_player()->stop();
}

void mod_synth_midi_player_backward()
{
	mod_synthesizer->midi_player->backward();
}

void mod_synth_midi_player_forward()
{
	mod_synthesizer->midi_player->forward();
}

void mod_synth_midi_player_set_auto_loop_back(bool state)
{
	mod_synthesizer->midi_player->set_auto_loop_back(state);
}

bool mod_synth_midi_player_get_auto_loop_back()
{
	return mod_synthesizer->midi_player->is_auto_loop_back_on();
}

void mod_synth_midi_player_set_playback_volume(int vol)
{
	mod_synthesizer->midi_player->set_playback_volume(vol);
}
int mod_synth_midi_player_get_playback_volume()
{
	return mod_synthesizer->midi_player->get_playback_volume();
}

void mod_synth_midi_player_set_playback_speed(int spd)
{
	return mod_synthesizer->midi_player->set_playback_speed(spd);
}

int mod_synth_midi_player_get_playback_speed()
{
	return mod_synthesizer->midi_player->get_playback_speed();
}

midi_file_meta_data_t mod_synth_midi_player_get_file_metadata()
{
	return mod_synthesizer->midi_player->get_file_metadata();
}

std::vector<simple_scale_segment_t> mod_synth_get_simple_scale_segments()
{
	return mod_synthesizer->midi_player->get_midi_file()->get_simple_scale_segments();
}



void mod_synth_register_midi_player_potision_update_callback(func_ptr_void_int_t ptr)
{
	mod_synthesizer->midi_player->register_midi_player_potision_update_callback(ptr);
}

void mod_synth_register_midi_player_total_song_playing_time_update_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->midi_player->register_midi_player_total_playing_time_update_callback(ptr);
}

void mod_synth_register_midi_player_song_playing_time_update_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->midi_player->register_midi_player_playing_time_update_callback(ptr);
}

void mod_synth_register_midi_player_song_remaining_playing_time_update_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->midi_player->register_midi_player_song_remaining_time_update_callback(ptr);
}

/******************************************************************
 *********************** Http Bridge API **************************
 ******************************************************************/

namespace {
	HttpBridge* bridge_instance = nullptr;
	lib_api_callback_t user_callback = nullptr; // Where the function pointer is stored
	std::mutex api_mutex;
}

void mod_synthesizer_http_server_register_callback(lib_api_callback_t callback) {
	std::lock_guard<std::mutex> lock(api_mutex);
	user_callback = callback; // Safely stores 'handle_incoming_parameters'
    
	// If the server happens to already be running, link it immediately
	if (bridge_instance != nullptr) {
		bridge_instance->register_parameter_update_callback([](int mod, int sub, int param, const std::string& type, const std::vector<uint8_t>& data) {
			if (user_callback) {
				user_callback(mod, sub, param, type.c_str(), data.data(), static_cast<int>(data.size()));
			}
		});
	}
}

bool mod_synthesizer_http_server_start(const char* host, int port) {
	std::string targetHost = (host == nullptr) ? "0.0.0.0" : host;

	{
		std::lock_guard<std::mutex> lock(api_mutex);
		if (bridge_instance != nullptr) {
			if (bridge_instance->is_running()) return true;
			delete bridge_instance;
		}

		// Create the brand-new bridge instance inside the library context
		bridge_instance = new HttpBridge();
        
		// =====================================================================
		// 🔥 CRITICAL FIX: Bind the inner loop to the stored user_callback!
		// Even if user_callback was registered hours ago in the constructor, 
		// this lambda will look up its current value whenever a web packet hits.
		// =====================================================================
		bridge_instance->register_parameter_update_callback([](int mod, int sub, int param, const std::string& type, const std::vector<uint8_t>& data) {
			if (user_callback != nullptr) {
				user_callback(mod, sub, param, type.c_str(), data.data(), static_cast<int>(data.size()));
			}
		});
	} // Unlock api_mutex here to prevent deadlocks before listening

	return bridge_instance->start(targetHost, port);
}

void mod_synthesizer_http_server_stop() {
	std::lock_guard<std::mutex> lock(api_mutex);
	if (bridge_instance != nullptr) {
		bridge_instance->stop();
		delete bridge_instance;
		bridge_instance = nullptr;
	}
}

bool mod_synthesizer_http_server_is_running() {
	std::lock_guard<std::mutex> lock(api_mutex);
	return (bridge_instance != nullptr && bridge_instance->is_running());
}

/******************************************************************
 *********************** Control Box API **************************
 ******************************************************************/


/**
*   @brief  Register a callback function that initiates a full GUI update based on control box event.
*   @param  funcPtrVoidVoid ptr  a pointer to the callback function ( void func(void) )
*   @return void
*/
void mod_synth_register_callback_control_box_event_update_ui(func_ptr_void_int_uint16_t ptr)
{
	mod_synthesizer->control_box_events_handler->register_callback_control_box_event_update_ui(ptr);
}

void mod_synth_unregister_callback_control_box_event_update_ui(func_ptr_void_int_uint16_t ptr)
{
	mod_synthesizer->control_box_events_handler->unregister_callback_control_box_event_update_ui(ptr);
}



/******************************************************************
 *********************** MIDI Mixer API **************************
 ******************************************************************/

void mod_synth_midi_mixer_set_channel_volume(int chan, int vol)
{
	if ((chan < 0) || (chan > 16) || (vol < 0) || (vol > 100))
	{
		return;
	}
	
	// Update the MIDI mixer settup parrameters
	//AdjSynth::get_instance()->midi_mixer_event(_MIDI_MIXER_1_EVENT,
	//	_MIXER_CHAN_1_LEVEL + chan,
	//	vol,
	//	ModSynth::get_instance()->adj_synth->get_active_common_params());
	
	ModSynth::get_instance()->get_midi_mixer()->api_settings_events_handler(
		_MIDI_MIXER_1_EVENT,
		_MIXER_CHAN_1_LEVEL + chan,
		vol,
		ModSynth::get_instance()->get_midi_mixer()->active_settings_params, 0); // no program.

	mod_synthesizer->midi_mapper->set_midi_channel_volume(chan, vol);
}

void mod_synth_midi_mixer_set_channel_pan(int chan, int pan)
{
	if ((chan < 0) || (chan > 16) || (pan < 0) || (pan > 100))
	{
		return;
	}
	
	// Update the MIDI mixer settup parrameters
	//AdjSynth::get_instance()->midi_mixer_event(_MIDI_MIXER_1_EVENT,
	//	_MIXER_CHAN_1_PAN + chan,
	//	pan,
	//	ModSynth::get_instance()->adj_synth->get_active_common_params());
	
	ModSynth::get_instance()->get_midi_mixer()->api_settings_events_handler(
		_MIDI_MIXER_1_EVENT,
		_MIXER_CHAN_1_PAN + chan,
		pan,
		ModSynth::get_instance()->get_midi_mixer()->active_settings_params,
		0); // no program.

	mod_synthesizer->midi_mapper->set_midi_channel_pan(chan, pan);
}

void mod_synth_midi_mixer_set_channel_pan_mod_level(int chan, int lvl)
{
	en_instruments_ids_t chan_allocated_instrument = mod_synth_get_allocated_midi_channel_synth(chan);
	
	// Update the MIDI mixer settup parrameters
	//AdjSynth::get_instance()->midi_mixer_event(_MIDI_MIXER_1_EVENT,
	//	_MIXER_CHAN_1_PAN_MOD_LFO_LEVEL + chan,
	//	lvl,
	//	ModSynth::get_instance()->adj_synth->get_active_common_params());
	
	ModSynth::get_instance()->get_midi_mixer()->api_settings_events_handler(
		_MIDI_MIXER_1_EVENT,
		_MIXER_CHAN_1_PAN_MOD_LFO_LEVEL + chan,
		lvl,
		ModSynth::get_instance()->get_midi_mixer()->active_settings_params,
		0); // no program.
	
	switch (chan_allocated_instrument)
	{
		case en_instruments_ids_t::fluid_synth:
			// Not supported?
			break;
		case en_instruments_ids_t::adj_analog_synth:
		case en_instruments_ids_t::adj_hammond_organ:
		case en_instruments_ids_t::adj_karplusstrong_string_synth:
		case en_instruments_ids_t::adj_pad_synth:
		case en_instruments_ids_t::adj_mso_synth:
		case en_instruments_ids_t::adj_waveform_synthesizer:
		case en_instruments_ids_t::analog_synth_preset_1:
		case en_instruments_ids_t::analog_synth_preset_2:
		case en_instruments_ids_t::analog_synth_preset_3:
		case en_instruments_ids_t::analog_synth_preset_4:
		case en_instruments_ids_t::analog_synth_preset_5:
		case en_instruments_ids_t::analog_synth_preset_6:
		case en_instruments_ids_t::analog_synth_preset_7:
		case en_instruments_ids_t::analog_synth_preset_8:
		case en_instruments_ids_t::analog_synth_preset_9:
		case en_instruments_ids_t::analog_synth_preset_10:
		case en_instruments_ids_t::analog_synth_preset_11:
		case en_instruments_ids_t::analog_synth_preset_12:
		case en_instruments_ids_t::analog_synth_preset_13:
		case en_instruments_ids_t::analog_synth_preset_14:
		case en_instruments_ids_t::analog_synth_preset_15:
		case en_instruments_ids_t::analog_synth_preset_16:

			mod_synthesizer->midi_mapper->set_midi_channel_pan_mod_lfo_level(chan, lvl);
			break;
		
		default:
			break;
	}
}

void mod_synth_midi_mixer_set_channel_pan_mod_lfo(int chan, int lfo)
{
	en_instruments_ids_t chan_allocated_instrument = mod_synth_get_allocated_midi_channel_synth(chan);
	
	// Update the MIDI mixer settup parrameters
	//AdjSynth::get_instance()->midi_mixer_event(_MIDI_MIXER_1_EVENT,
	//	_MIXER_CHAN_1_PAN_MOD_LFO + chan,
	//	lfo,
	//	ModSynth::get_instance()->adj_synth->get_active_common_params());
	
	ModSynth::get_instance()->get_midi_mixer()->api_settings_events_handler(
		_MIDI_MIXER_1_EVENT,
		_MIXER_CHAN_1_PAN_MOD_LFO + chan,
		lfo,
		ModSynth::get_instance()->get_midi_mixer()->active_settings_params,
		0); // no program.
	
	switch (chan_allocated_instrument)
	{
	case en_instruments_ids_t::fluid_synth:
		// Not supported?
		break;
	case en_instruments_ids_t::adj_analog_synth:
	case en_instruments_ids_t::adj_hammond_organ:
	case en_instruments_ids_t::adj_karplusstrong_string_synth:
	case en_instruments_ids_t::adj_pad_synth:
	case en_instruments_ids_t::adj_mso_synth:
	case en_instruments_ids_t::adj_waveform_synthesizer:
	case en_instruments_ids_t::analog_synth_preset_1:
	case en_instruments_ids_t::analog_synth_preset_2:
	case en_instruments_ids_t::analog_synth_preset_3:
	case en_instruments_ids_t::analog_synth_preset_4:
	case en_instruments_ids_t::analog_synth_preset_5:
	case en_instruments_ids_t::analog_synth_preset_6:
	case en_instruments_ids_t::analog_synth_preset_7:
	case en_instruments_ids_t::analog_synth_preset_8:
	case en_instruments_ids_t::analog_synth_preset_9:
	case en_instruments_ids_t::analog_synth_preset_10:
	case en_instruments_ids_t::analog_synth_preset_11:
	case en_instruments_ids_t::analog_synth_preset_12:
	case en_instruments_ids_t::analog_synth_preset_13:
	case en_instruments_ids_t::analog_synth_preset_14:
	case en_instruments_ids_t::analog_synth_preset_15:
	case en_instruments_ids_t::analog_synth_preset_16:
		mod_synthesizer->midi_mapper->set_midi_channel_pan_mod_lfo(chan, lfo);
		
		break;
		
	default:
		break;
	}
}

void mod_synth_midi_mixer_set_channel_send_level(int chan, int snd)
{
	en_instruments_ids_t chan_allocated_instrument = mod_synth_get_allocated_midi_channel_synth(chan);
	
	// Update the MIDI mixer settup parrameters
	//AdjSynth::get_instance()->midi_mixer_event(_MIDI_MIXER_1_EVENT,
	//	_MIXER_CHAN_1_SEND + chan,
	//	snd,
	//	ModSynth::get_instance()->adj_synth->get_active_common_params());
	
	ModSynth::get_instance()->get_midi_mixer()->api_settings_events_handler(
		_MIDI_MIXER_1_EVENT,
		_MIXER_CHAN_1_SEND + chan,
		snd,
		ModSynth::get_instance()->get_midi_mixer()->active_settings_params,
		0); // no program.
	
	switch (chan_allocated_instrument)
	{
	case en_instruments_ids_t::fluid_synth:
		// Not supported?
		break;
	case en_instruments_ids_t::adj_analog_synth:
	case en_instruments_ids_t::adj_hammond_organ:
	case en_instruments_ids_t::adj_karplusstrong_string_synth:
	case en_instruments_ids_t::adj_pad_synth:
	case en_instruments_ids_t::adj_mso_synth:
	case en_instruments_ids_t::adj_waveform_synthesizer:
	case en_instruments_ids_t::analog_synth_preset_1:
	case en_instruments_ids_t::analog_synth_preset_2:
	case en_instruments_ids_t::analog_synth_preset_3:
	case en_instruments_ids_t::analog_synth_preset_4:
	case en_instruments_ids_t::analog_synth_preset_5:
	case en_instruments_ids_t::analog_synth_preset_6:
	case en_instruments_ids_t::analog_synth_preset_7:
	case en_instruments_ids_t::analog_synth_preset_8:
	case en_instruments_ids_t::analog_synth_preset_9:
	case en_instruments_ids_t::analog_synth_preset_10:
	case en_instruments_ids_t::analog_synth_preset_11:
	case en_instruments_ids_t::analog_synth_preset_12:
	case en_instruments_ids_t::analog_synth_preset_13:
	case en_instruments_ids_t::analog_synth_preset_14:
	case en_instruments_ids_t::analog_synth_preset_15:
	case en_instruments_ids_t::analog_synth_preset_16:
		mod_synthesizer->midi_mapper->set_midi_channel_send(chan, snd);
		break;
		
	default:
		break;
	}
}

void mod_synth_midi_mixer_set_channel_static_volume(int chan, bool state)
{
	if (state)
	{
		mod_synthesizer->midi_mapper->enable_midi_channel_block_volume_commands(chan);
	}
	else
	{
		mod_synthesizer->midi_mapper->disable_midi_channel_block_volume_commands(chan);
	}
}

void mod_synth_midi_mixer_update_gui()
{
	mod_synthesizer->get_midi_mixer()->update_midi_mixer_gui();
}

void mod_synth_register_midi_mixer_channel_volume_update_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->get_midi_mixer()->register_midi_mixer_channel_volume_update_callback(ptr);
}


void mod_synth_register_midi_mixer_channel_pan_update_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->get_midi_mixer()->register_midi_mixer_channel_pan_update_callback(ptr);
}

void mod_synth_register_midi_mixer_channel_send_update_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->get_midi_mixer()->register_midi_mixer_channel_send_update_callback(ptr);
}

void mod_synth_register_midi_mixer_channel_pan_mod_lfo_update_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->get_midi_mixer()->register_midi_mixer_channel_pan_mod_lfo_update_callback(ptr);
}

void mod_synth_register_midi_mixer_channel_pan_mod_lfo_level_update_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->get_midi_mixer()->register_midi_mixer_channel_pan_mod_lfo_level_update_callback(ptr);
}

void mod_synth_register_midi_mixer_channel_static_volume_update_callback(func_ptr_void_int_bool_t ptr)
{
	
}

/******************************************************************
 *********************** MIDI Mapper API **************************
 ******************************************************************/

void mod_synth_register_midi_channel_volume_control_command_trapped_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->midi_mapper->register_midi_channel_volume_control_command_trap_callback(ptr);
}

void mod_synth_register_midi_channel_change_program_command_trapped_callback(func_ptr_void_int_int_t ptr)
{
	mod_synthesizer->midi_mapper->register_midi_channel_change_program_command_trap_callback(ptr);
}

void mod_synth_register_midi_channel_active_indication_update_callback(func_ptr_void_int_bool_t ptr)
{
	mod_synthesizer->midi_mapper->register_midi_channel_active_indication_update_callback(ptr);
}

/******************************************************************
 *********************** Patches Management API **************************
 ******************************************************************/

void mod_synth_register_callback_get_active_instruments_names_list(func_ptr_vector_std_string_void_t ptr)
{
	return mod_synthesizer->patches_handler->register_callback_get_active_instruments_names_list(ptr);
}

int mod_synth_save_patch_file(std::string file_path)
{
	return mod_synthesizer->patches_handler->save_patch_file(file_path);
}

int mod_synth_load_patch_file(std::string file_path)
{
	int res = 0;

	XML_files *xml_files = new XML_files();

	mod_synthesizer->patches_handler->disconnect_current_oppened_instruments_midi_in_connections();
	mod_synthesizer->patches_handler->close_current_oppened_instruments();
	res = mod_synthesizer->patches_handler->load_patch_file(file_path);

	// TODO: selcte file name base on patch name or instrument names
	file_path = xml_files->get_xml_file_path(file_path) + "Adj-Analog-Synth-settings.xml";

	/* Moved to patches.cpp*/
	//res |= mod_synthesizer->get_analog_synth()->instrument_settings->read_settings_file(
	//	mod_synthesizer->get_analog_synth()->active_preset_settings_params,
	//	file_path,
	//	_ADJ_SYNTH_PRESET_PARAMS, _SKETCH_PROGRAM_1); // TODO: fix sketch number

	return res;
}


void callback_message_id(int mssgid)
{
	if (callback_ptr_message_id)
	{	
		(*callback_ptr_message_id)(mssgid);
	}
}



