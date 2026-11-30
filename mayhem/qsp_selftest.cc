// Functional oracle for the search provider (src/searchprovider.cc), built with normal flags:
// feeds known search terms / configuration through the real handle_terms and load_preferences_search
// and checks the exact result strings GNOME Shell would show. Prints "PASS <name>" / "FAIL <name>"
// per case; mayhem/test.sh counts them.
#include "qsp_common.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static std::string first_result(const char *term) {
	gchar *terms[] = {(gchar *) term, NULL};
	GVariant *r = qsp_initial_result_set(terms);
	std::string out;
	GVariantIter it;
	const gchar *s;
	g_variant_iter_init(&it, r);
	while(g_variant_iter_next(&it, "&s", &s)) {
		if(strncmp(s, "copy-to-clipboard", 17) == 0) { out = s + 17; break; }
	}
	g_variant_unref(r);
	return out;
}

static void check(const char *name, const char *term, const char *expected) {
	std::string got = first_result(term);
	// Digit groups / unit separators are printed with Unicode spaces; compare them as ASCII spaces.
	for(const char *sp : {"\xe2\x80\x89", "\xe2\x80\xaf", "\xc2\xa0"}) {
		size_t i;
		while((i = got.find(sp)) != std::string::npos) got.replace(i, strlen(sp), " ");
	}
	if(got == expected) {
		printf("PASS %s\n", name);
	} else {
		printf("FAIL %s: %s -> [%s], expected [%s]\n", name, term, got.c_str(), expected);
		failures++;
	}
}

static void write_cfg(const char *content) {
	std::string p = qsp_cfg_dir + "/qalculate-gtk.cfg";
	FILE *f = fopen(p.c_str(), "w");
	fputs(content, f);
	fclose(f);
	qsp_reset();
	load_preferences_search();
}

int main(int argc, char **argv) {
	bool dump = argc > 1;
	qsp_init();
	if(dump) {
		for(int i = 1; i < argc; i++) printf("[%s] -> [%s]\n", argv[i], first_result(argv[i]).c_str());
		return 0;
	}
	qsp_reset();
	check("unit_conversion", "5 ft to m", "= 1.524 m");
	check("addition", "2+3", "= 5");
	check("cached_repeat", "2+3", "= 5");
	check("factorize", "factor 360", "= 2³ × 3² × 5");
	check("hex_input", "0x1F + 10", "= 41");
	check("where_clause", "x^2 = 4 where x > 0", "x = 2");
	check("to_binary", "2 + 2 to bin", "= 0000 0100");
	check("approximate", "sqrt(2)*3", "≈ 4.242 640 687");
	check("complex_units", "1/(i*2pi*50Hz*300uF)", "≈ −10.610 329 54i Ω");
	check("plain_number_rejected", "42", "");
	check("unknown_word_rejected", "hello", "");
	write_cfg("version=5.13.0\nmin_deci=3\nuse_min_deci=1\n");
	check("cfg_min_decimals", "2+3", "= 5.000");
	write_cfg("version=5.13.0\ndecimal_comma=1\n");
	check("cfg_decimal_comma", "sqrt(2)*3", "≈ 4,242 640 687");
	write_cfg("version=5.13.0\nmax_deci=2\nuse_max_deci=1\n");
	check("cfg_max_decimals", "sqrt(2)*3", "≈ 4.24");
	write_cfg("");
	check("cfg_empty_defaults", "sqrt(2)*3", "≈ 4.242 640 687");
	return failures ? 1 : 0;
}
