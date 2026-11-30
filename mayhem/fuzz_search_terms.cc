// Fuzz target: the GNOME Shell search provider's org.gnome.Shell.SearchProvider2 GetInitialResultSet /
// GetSubsearchResultSet methods (src/searchprovider.cc), which receive the words the user typed in the
// Shell overview as a D-Bus string array and evaluate them with libqalculate (handle_terms: to/where
// splitting, factor/expand, autocalculability checks, unit conversion and result printing).
//
// Input: newline-separated terms. D-Bus type 's' strings are valid UTF-8 without NUL bytes (D-Bus
// specification, "Valid UTF-8 strings"; GDBus rejects anything else before the handler runs), so
// other inputs are rejected with -1.
#include "qsp_common.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <vector>

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
	qsp_init();
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	if(size > 4096) return -1;
	if(memchr(data, 0, size)) return -1;
	if(!g_utf8_validate((const gchar *) data, (gssize) size, NULL)) return -1;
	std::string input((const char *) data, size);
	gchar **terms = g_strsplit(input.c_str(), "\n", -1);

	qsp_reset();
	// Initial search, then the Shell's subsearch with the same terms (served from the cache).
	GVariant *r1 = qsp_initial_result_set(terms);
	GVariant *r2 = qsp_initial_result_set(terms);
	g_variant_unref(r1);
	g_variant_unref(r2);
	g_strfreev(terms);
	return 0;
}
