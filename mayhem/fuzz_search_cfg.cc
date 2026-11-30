// Fuzz target: the search provider's configuration reader load_preferences_search()
// (src/searchprovider.cc), which parses the user's $XDG_CONFIG_HOME/qalculate/qalculate-gtk.cfg
// (key=value lines: version, precision, bases, rounding, separators, assumptions, ...) at startup, and
// then the settings it produced applied to evaluating fixed search terms through GetInitialResultSet.
//
// Input: the configuration file, written to the private config directory before each call.
#include "qsp_common.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

static std::string cfg_path;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
	qsp_init();
	cfg_path = qsp_cfg_dir + "/qalculate-gtk.cfg";
	return 0;
}

static const char *const kTerms[] = {
	"5 ft to m", "sqrt(2)*3", "1/(i*2pi*50Hz*300uF)", "0x1F + 10", "100 C to F", "factor 360",
	"x^2 = 4 where x > 0", "1/3 to fraction",
};

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	if(size > 65536) return -1;
	FILE *f = fopen(cfg_path.c_str(), "wb");
	if(!f) abort();
	if(size && fwrite(data, 1, size, f) != size) abort();
	fclose(f);

	qsp_reset();
	load_preferences_search();
	qsp_apply_search_prefs();
	for(const char *t : kTerms) {
		gchar *terms[] = {(gchar *) t, NULL};
		GVariant *r = qsp_initial_result_set(terms);
		g_variant_unref(r);
	}
	return 0;
}
