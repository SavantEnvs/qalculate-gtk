// Shared setup for the qalculate-gtk search-provider harnesses.
//
// The harness TUs are linked with src/searchprovider.cc compiled with -Dmain=qsp_main, so the
// upstream functions (handle_terms, load_preferences_search) and globals are the real ones. qsp_init()
// performs the same calculator setup as searchprovider.cc's main() (minus the GApplication run),
// against private XDG directories so nothing reads or writes the user's real configuration.
#pragma once

#include <gio/gio.h>
#include <glib.h>
#include <libqalculate/qalculate.h>

#include <stdlib.h>
#include <string>
#include <unordered_map>

// From src/searchprovider.cc.
void handle_terms(gchar *joined_terms, GVariantBuilder &builder);
void load_preferences_search();
extern std::unordered_map<std::string, std::string> expressions;
extern std::unordered_map<std::string, std::string> results;
extern bool search_do_imaginary_j;
extern std::string search_default_currency;

static std::string qsp_cfg_dir;
static AssumptionType qsp_assumption_type;
static AssumptionSign qsp_assumption_sign;
static Unit *qsp_local_currency;

static void qsp_init() {
	const char *tmp = getenv("TMPDIR");
	if(!tmp || !*tmp) tmp = "/tmp";
	std::string tmpl = std::string(tmp) + "/qsp-XXXXXX";
	char *dir = g_mkdtemp(g_strdup(tmpl.c_str()));
	if(!dir) abort();
	std::string base = dir;
	g_free(dir);
	std::string cfg = base + "/config", data = base + "/data", cache = base + "/cache";
	setenv("XDG_CONFIG_HOME", cfg.c_str(), 1);
	setenv("XDG_DATA_HOME", data.c_str(), 1);
	setenv("XDG_CACHE_HOME", cache.c_str(), 1);
	qsp_cfg_dir = cfg + "/qalculate";
	g_mkdir_with_parents(qsp_cfg_dir.c_str(), 0700);
	g_mkdir_with_parents((data + "/qalculate").c_str(), 0700);
	g_mkdir_with_parents((cache + "/qalculate").c_str(), 0700);

	// As searchprovider.cc main(), with the locale pinned so results do not depend on the host.
	new Calculator(true);
	CALCULATOR->setExchangeRatesWarningEnabled(false);
	load_preferences_search();
	CALCULATOR->loadExchangeRates();
	if(!CALCULATOR->loadGlobalDefinitions()) abort();
	CALCULATOR->loadLocalDefinitions();
	qsp_assumption_type = CALCULATOR->defaultAssumptions()->type();
	qsp_assumption_sign = CALCULATOR->defaultAssumptions()->sign();
	qsp_local_currency = CALCULATOR->getLocalCurrency();
}

// The part of searchprovider.cc main() that runs after the definitions load and acts on two settings
// load_preferences_search() only stores: the default currency and "j" as the imaginary unit.
static inline void qsp_apply_search_prefs() {
	if(!search_default_currency.empty()) {
		Unit *u = CALCULATOR->getActiveUnit(search_default_currency);
		if(u) CALCULATOR->setLocalCurrency(u);
	}
	if(search_do_imaginary_j && CALCULATOR->v_i->hasName("j") == 0) {
		ExpressionName ename = CALCULATOR->v_i->getName(1);
		ename.name = "j";
		ename.reference = false;
		CALCULATOR->v_i->addName(ename, 1, true);
		CALCULATOR->v_i->setChanged(false);
	}
}

// Restore the process-global calculator settings load_preferences_search() can change but does not
// reset itself (it does reset precision, interval arithmetic and binary prefixes), and drop the
// search provider's term->result cache, so each input's result depends only on that input.
static void qsp_reset() {
	expressions.clear();
	results.clear();
	CALCULATOR->setVariableUnitsEnabled(true);
	CALCULATOR->useDecimalPoint(false);
	CALCULATOR->defaultAssumptions()->setType(qsp_assumption_type);
	CALCULATOR->defaultAssumptions()->setSign(qsp_assumption_sign);
	if(qsp_local_currency) CALCULATOR->setLocalCurrency(qsp_local_currency);
	size_t j = CALCULATOR->v_i->hasName("j");
	if(j > 0) {
		CALCULATOR->v_i->removeName(j);
		CALCULATOR->v_i->setChanged(false);
	}
	search_default_currency.clear();
	search_do_imaginary_j = false;
	CALCULATOR->clearMessages();
}

// GetInitialResultSet: the D-Bus method body joins the terms with " " and calls handle_terms; the
// GVariant it builds is what GNOME Shell receives. Returns the result ids.
static GVariant *qsp_initial_result_set(gchar **terms) {
	gchar *joined_terms = g_strjoinv(" ", terms);
	GVariantBuilder builder;
	handle_terms(joined_terms, builder);
	g_free(joined_terms);
	return g_variant_ref_sink(g_variant_builder_end(&builder));
}
