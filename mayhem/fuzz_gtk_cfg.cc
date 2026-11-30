// Fuzz target: qalculate-gtk's startup configuration reader load_preferences() (src/mainwindow.cc),
// which parses the user's $XDG_CONFIG_HOME/qalculate/qalculate-gtk.cfg before the main window exists
// ([General]/[Mode]/[Plotting] sections, saved modes, keyboard shortcuts, custom keypad buttons,
// history and per-view settings handed to keypad.cc, historyview.cc, menubar.cc, ...).
//
// The GUI sources are linked with main.cc's main renamed; this harness performs the part of
// create_application() (src/main.cc) that precedes load_preferences(): a Calculator instance.
//
// Input: the configuration file, written to a private config directory before each call. If the input
// contains the line "%%history%%", the bytes after it are written to qalculate-gtk.history, the
// separate history file load_preferences() also reads (same parser) when the cfg sets
// save_history_separately=1; otherwise that file is removed.
#include <glib.h>
#include <glib/gstdio.h>
#include <libqalculate/qalculate.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#include <gtk/gtk.h>
#include "keypad.h"
#include "modes.h"

void load_preferences();  // src/mainwindow.h

// Globals load_preferences() appends to without clearing (it is meant to run once per process); they
// are emptied before every input so each input's result depends only on that input.
extern std::vector<std::string> recent_functions_pre, recent_variables_pre, recent_units_pre;  // mainwindow.cc
extern std::vector<mode_struct> modes;                                                            // modes.cc
extern std::deque<std::string> inhistory;                                                         // historyview.cc
extern std::deque<bool> inhistory_protected;
extern std::deque<int> inhistory_type;
extern std::deque<int> inhistory_value;
extern std::deque<time_t> inhistory_time;
extern std::vector<std::string> history_bookmarks;
extern std::unordered_map<std::string, size_t> history_bookmark_titles;
extern std::vector<custom_button> custom_buttons;                                               // keypad.cc
extern int old_history_format;
extern size_t pref_bookmark_index;
extern time_t pref_history_time;

static std::string init_dgs, init_dgf;

static void reset_state() {
	// Calculator settings load_preferences() changes only when the cfg names them: decimal_comma
	// (useDecimalComma) and custom digit grouping (local_digit_group_*). Restore the startup values.
	CALCULATOR->useDecimalPoint(false);
	CALCULATOR->local_digit_group_separator = init_dgs;
	CALCULATOR->local_digit_group_format = init_dgf;
	recent_functions_pre.clear();
	recent_variables_pre.clear();
	recent_units_pre.clear();
	modes.clear();
	custom_buttons.clear();  // re-initialized by read_keypad_settings_line()
	inhistory.clear();
	inhistory_protected.clear();
	inhistory_type.clear();
	inhistory_value.clear();
	inhistory_time.clear();
	history_bookmarks.clear();
	history_bookmark_titles.clear();
	old_history_format = -1;
	pref_bookmark_index = 0;
	pref_history_time = 0;
}

static std::string cfg_path, hist_path;
static const char kHistSep[] = "\n%%history%%\n";

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
	const char *tmp = getenv("TMPDIR");
	if(!tmp || !*tmp) tmp = "/tmp";
	std::string tmpl = std::string(tmp) + "/qgtk-XXXXXX";
	char *dir = g_mkdtemp(g_strdup(tmpl.c_str()));
	if(!dir) abort();
	std::string base = dir;
	g_free(dir);
	setenv("XDG_CONFIG_HOME", (base + "/config").c_str(), 1);
	setenv("XDG_DATA_HOME", (base + "/data").c_str(), 1);
	setenv("XDG_CACHE_HOME", (base + "/cache").c_str(), 1);
	setenv("HOME", base.c_str(), 1);  // getOldLocalDir() fallback stays inside the private dir
	std::string cfg_dir = base + "/config/qalculate";
	g_mkdir_with_parents(cfg_dir.c_str(), 0700);
	cfg_path = cfg_dir + "/qalculate-gtk.cfg";
	hist_path = cfg_dir + "/qalculate-gtk.history";
	new Calculator(true);
	init_dgs = CALCULATOR->local_digit_group_separator;
	init_dgf = CALCULATOR->local_digit_group_format;
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	if(size > 65536) return -1;
	std::string in((const char *) data, size);
	size_t sep = in.find(kHistSep);
	std::string cfg = sep == std::string::npos ? in : in.substr(0, sep + 1);
	FILE *f = fopen(cfg_path.c_str(), "wb");
	if(!f) abort();
	if(!cfg.empty() && fwrite(cfg.data(), 1, cfg.size(), f) != cfg.size()) abort();
	fclose(f);
	if(sep == std::string::npos) {
		g_unlink(hist_path.c_str());
	} else {
		std::string hist = in.substr(sep + sizeof(kHistSep) - 1);
		f = fopen(hist_path.c_str(), "wb");
		if(!f) abort();
		if(!hist.empty() && fwrite(hist.data(), 1, hist.size(), f) != hist.size()) abort();
		fclose(f);
	}
	reset_state();
	load_preferences();
	return 0;
}
