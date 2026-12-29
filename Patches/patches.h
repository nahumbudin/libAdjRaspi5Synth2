/**
* @file		patch.cpp
*	@author		Nahum Budin
*	@date		24-Dec-2026
*	@version	1.2
*					Added suport for waveform synthesizer instrument.
*					
*	@brief		Modular synthersizer patches handling.
*
*	History: 
*			ver 1.1  22-Sep-2025	
*				1. Code refactoring rename modules to instruments
*				2. Implementation: init connections before opening instruments as some instruments initialization are utilizing MIDI messages
*				3. Add Presets handling.	
*			Ver 1.0  29-Aug-2024	Initial
*/

/**
*	Here we handle the sysnthesizer patches.
*	A patch is a set of active instruments and their connected MIDI and audio connections.
*	Patches are stored as hirarcial JSON files.
*	A patch general structure looks like:
*	
*	{
*		"name": "patch name string",
*		"patches" : [
*			{
*				"name": "instrument  1 name string id",
*				"settings_file: "instrument 1 settings.html file name",
*				"connections": [
*					{ "midi input connections": [
*						{ connection 1 TBD },
*						{ connection 2 TBD },
*						{ connectin n TBD } ]
*					},
*					{ "midi output connections": [
*						{ connection 1 TBD },
*						{ connection 2 TBD },
*						{ connectin n TBD } ]
*					},
*					{ "jack audio output connections": [
*						{ connection 1 TBD },
*						{ connection 2 TBD },
*						{ connectin n TBD } ]
*					},
*					{ "jack audio input connections": [
*						{ connection 1 TBD },
*						{ connection 2 TBD },
*						{ connectin n TBD } ]
*					} ],
*			},
*			{
*				"name": "instrument  2 name string id",
*				"settings_file: "instrument 2 settings.html file name",
*				"connections": [
*				
*			}]
*				
*	}
*
*/

#pragma once

#include "../rapidjson/document.h"
#include "../Jack/jackConnections.h"

#include "../LibAPI/types.h"


class PatchsHandler
{
  public:
	~PatchsHandler();

	static PatchsHandler *get_patchs_handler_instance();

	int save_patch_file(std::string file_path);
	int load_patch_file(std::string file_path);

	int close_current_oppened_instruments();
	int disconnect_current_oppened_instruments_midi_in_connections();

	void register_callback_get_active_instruments_names_list(func_ptr_vector_std_string_void_t ptr);

	string get_jack_client_name_for_instrument(const string &instrument_name);

  private:
	PatchsHandler();

	int create_active_instruments_settings_files(vector<string> inst_names, string patch_file_path);

	int implement_patch(vector<string> active_instruments, vector<string> settings_files,
						vector<vector<string>> midi_in_connections,
						vector<s_jack_connection_t> jack_right_out_connections_vector,
						vector<s_jack_connection_t> jack_left_out_connections_vector,
						string file_path);

	static PatchsHandler *patch_handler_instance;

	func_ptr_vector_std_string_void_t callback_get_active_instruments_names_list_ptr;
};
