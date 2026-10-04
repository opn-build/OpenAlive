package i18n

import (
	"encoding/json"
	"testing"
)

func TestEmbeddedTableLoads(t *testing.T) {
	defer SetLang("en")
	// Every advertised language must exist in the embedded JSON: SetLang only
	// keeps the requested code when it parsed successfully, else it falls back
	// to "en".
	for _, lang := range order {
		SetLang(lang)
		if Lang() != lang {
			t.Errorf("SetLang(%q) resolved to %q; language missing from strings.json", lang, Lang())
		}
		if tb := current.Load().(*table); len(tb.active) == 0 {
			t.Errorf("language %q loaded an empty string table", lang)
		}
	}
}

func TestSubstitutionAndFallback(t *testing.T) {
	SetLang("en")
	if got := T("status.state", "label", "Active"); got != "Status: Active" {
		t.Errorf("substitution failed: %q", got)
	}

	// Unknown language falls back to English.
	SetLang("xx")
	if Lang() != "en" {
		t.Errorf("unknown lang should fall back to en, got %q", Lang())
	}

	// Unknown key echoes the key.
	if got := T("no.such.key"); got != "no.such.key" {
		t.Errorf("unknown key should echo, got %q", got)
	}
}

func TestSpanishResolves(t *testing.T) {
	SetLang("es")
	if got := T("tab.status"); got != "Estado" {
		t.Errorf("es tab.status = %q, want Estado", got)
	}
}

// Every language must define exactly the English key set, so new strings can't
// silently fall back to English in one locale.
func TestAllLanguagesHaveSameKeys(t *testing.T) {
	var all map[string]map[string]string
	if err := json.Unmarshal(stringsJSON, &all); err != nil {
		t.Fatal(err)
	}
	for _, lang := range order {
		for k := range all["en"] {
			if _, ok := all[lang][k]; !ok {
				t.Errorf("%s: missing key %q", lang, k)
			}
		}
		for k := range all[lang] {
			if _, ok := all["en"][k]; !ok {
				t.Errorf("%s: extra key %q not in en", lang, k)
			}
		}
	}
}

func TestDialogButtonKeysExist(t *testing.T) {
	defer SetLang("en")
	SetLang("en")
	for _, k := range []string{"dialog.save", "dialog.discard"} {
		if T(k) == k {
			t.Errorf("missing key %q", k)
		}
	}
}
