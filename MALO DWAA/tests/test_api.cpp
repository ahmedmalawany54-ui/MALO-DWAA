#include <iostream>
#include <cassert>
#include "../src/Api.hpp"

// Parse JSON text into a FRESH value (and make sure it is valid JSON).
JsonValue parse(const std::string& text) {
    JsonValue v;
    std::string err;
    bool ok = parseJson(text, v, err);
    assert(ok);
    return v;
}

bool isOk(const JsonValue& v) {
    const JsonValue* x = v.get("ok");
    return x && x->type == JsonValue::Bool && x->boolean;
}

// Is there an item with this "name" in the autocomplete array?
bool hasName(const JsonValue& arr, const std::string& name) {
    for (const JsonValue& it : arr.items)
        if (it.getString("name") == name) return true;
    return false;
}

int main() {
    // ---------- JSON writing helpers ----------
    assert(jsonEscape("a\"b") == "a\\\"b");
    assert(jsonEscape("line1\nline2") == "line1\\nline2");
    assert(jsonEscape("back\\slash") == "back\\\\slash");
    assert(jsonEscape("بنادول") == "بنادول");              // Arabic stays as it is
    assert(jsonEscape(std::string(1, '\x01')) == "\\u0001");
    assert(quote("x") == "\"x\"");
    assert(joinJson({"1", "2", "3"}) == "1,2,3");
    assert(joinJson({}) == "");
    {
        JsonValue e = parse(errorJson("bad \"thing\""));
        assert(!isOk(e) && e.get("ok") != nullptr);
        assert(e.getString("error") == "bad \"thing\"");
    }

    // ---------- Before loading: everything fails politely ----------
    PharmaApi api;
    assert(!api.isReady());
    {
        JsonValue v = parse(api.info());
        assert(v.get("ok") != nullptr && !isOk(v));
        assert(api.autocomplete("pan") == "[]");
        JsonValue c = parse(api.check(R"json(["panadol"])json"));
        assert(c.get("ok") != nullptr && !isOk(c));
    }

    // ---------- Loading ----------
    {
        PharmaApi bad;
        assert(!bad.init("not json"));
        assert(!bad.error().empty());
        assert(!bad.isReady());
    }
    std::string text;
    assert(DrugDatabase::readFile("data/drugs.json", text));
    assert(api.init(text));
    assert(api.isReady());
    assert(!api.init(text));                       // loading twice is refused
    assert(api.isReady());                         // ...and nothing breaks

    {
        JsonValue v = parse(api.info());
        assert(isOk(v));
        assert(v.getInt("drugCount") == 16);
        assert(v.getInt("interactionCount") == 13);
        assert(!v.getString("status").empty());
        assert(v.getArray("loadWarnings").empty());
    }

    // ---------- Autocomplete ----------
    {
        JsonValue v = parse(api.autocomplete("pan"));
        assert(v.type == JsonValue::Array);
        assert(hasName(v, "panadol"));
        for (const JsonValue& it : v.items)
            if (it.getString("name") == "panadol")
                assert(it.get("drug")->getString("name") == "paracetamol");
    }
    {   // Arabic prefix
        JsonValue v = parse(api.autocomplete("بن"));
        assert(hasName(v, "بنادول"));
    }
    {   // Franco prefix: bna -> بنا -> بنادول
        JsonValue v = parse(api.autocomplete("bna"));
        assert(hasName(v, "بنادول"));
    }
    {   // limit works, shortest names first
        JsonValue v = parse(api.autocomplete("a", 3));
        assert(v.items.size() == 3);
        for (size_t i = 1; i < v.items.size(); i++)
            assert(v.items[i - 1].getString("name").size() <= v.items[i].getString("name").size());
    }
    assert(api.autocomplete("") == "[]");
    assert(api.autocomplete("   ") == "[]");
    assert(api.autocomplete("zzzz") == "[]");

    // ---------- Check: one major pair ----------
    {
        JsonValue v = parse(api.check(R"json(["warfarin","aspirin"])json"));
        assert(isOk(v));
        assert(!v.getString("dataStatus").empty());     // the "needs verification" note travels with the result
        assert(v.getArray("resolved").size() == 2);
        assert(v.getArray("drugs").size() == 2);
        const std::vector<JsonValue>& w = v.getArray("warnings");
        assert(w.size() == 1);
        assert(w[0].getString("severity") == "major");
        assert(w[0].getInt("level") == 3);
        assert(!w[0].getString("summaryEn").empty());
        assert(!w[0].getString("summaryAr").empty());
        assert(!w[0].getString("actionEn").empty());
        assert(!w[0].getString("actionAr").empty());
        assert(w[0].get("verified") != nullptr && !isOk(w[0]));   // verified = false
        assert(w[0].get("drugA")->type == JsonValue::Object);
        assert(v.getArray("groups").empty());
        assert(v.getArray("noInteraction").empty());
    }

    // ---------- Check: nothing in the dataset (never say "safe") ----------
    {
        std::string out = api.check(R"json(["panadol","brufen"])json");
        assert(out.find("safe") == std::string::npos);
        JsonValue v = parse(out);
        assert(isOk(v));
        assert(v.getArray("warnings").empty());
        assert(v.getArray("noInteraction").size() == 1);
        const JsonValue& pair = v.getArray("noInteraction")[0];
        assert(pair.get("a")->type == JsonValue::Object);
        assert(pair.get("b")->type == JsonValue::Object);
    }

    // ---------- Check: Franco + typo + Arabic = the same drug ----------
    {
        JsonValue v = parse(api.check(R"json(["bnadol","panadl","بنادول"])json"));
        assert(isOk(v));
        const std::vector<JsonValue>& r = v.getArray("resolved");
        assert(r.size() == 3);
        assert(r[0].getString("kind") == "franco");
        assert(r[1].getString("kind") == "fuzzy");
        assert(r[1].getInt("distance") == 1);
        assert(r[1].getString("matched") == "panadol");
        assert(r[2].getString("kind") == "exact");
        assert(r[0].get("drug")->getString("name") == "paracetamol");
        assert(r[0].getInt("drugId") == r[1].getInt("drugId"));
        assert(r[1].getInt("drugId") == r[2].getInt("drugId"));
        assert(v.getArray("drugs").size() == 1);
        assert(v.getArray("sameIngredient").size() == 2);
        assert(v.getArray("warnings").empty());
    }

    // ---------- Check: ranking + risky group ----------
    {
        JsonValue v = parse(api.check(R"json(["warfarin","aspirin","ibuprofen"])json"));
        const std::vector<JsonValue>& w = v.getArray("warnings");
        assert(w.size() == 3);
        assert(w[0].getInt("level") == 3);
        assert(w[1].getInt("level") == 3);
        assert(w[2].getInt("level") == 2);
        const std::vector<JsonValue>& g = v.getArray("groups");
        assert(g.size() == 1);
        assert(g[0].getArray("drugs").size() == 3);
        assert(g[0].getInt("totalSeverity") == 8);
        assert(g[0].getInt("maxSeverity") == 3);
        assert(g[0].getInt("pairCount") == 3);
    }

    // ---------- Check: unknown name ----------
    {
        JsonValue v = parse(api.check(R"json(["xyzxyzxyz","panadol"])json"));
        assert(isOk(v));
        const JsonValue& r0 = v.getArray("resolved")[0];
        assert(r0.getString("kind") == "notFound");
        assert(r0.getInt("drugId") == -1);
        assert(r0.get("drug") == nullptr);
        assert(r0.getArray("suggestions").empty());
        assert(v.getArray("drugs").size() == 1);
    }

    // ---------- Check: ambiguous typo -> suggestions, no guess ----------
    {
        PharmaApi small;
        assert(small.init(R"json({"drugs":[{"name":"abcdef"},{"name":"abcdeg"}]})json"));
        JsonValue v = parse(small.check(R"json(["abcdez"])json"));
        assert(isOk(v));
        const JsonValue& r0 = v.getArray("resolved")[0];
        assert(r0.getString("kind") == "notFound");
        assert(r0.getInt("drugId") == -1);
        assert(r0.getArray("suggestions").size() == 2);
    }

    // ---------- Check: special characters survive the round trip ----------
    {
        JsonValue v = parse(api.check(R"json(["a\"b","بنادول"])json"));
        assert(isOk(v));
        assert(v.getArray("resolved")[0].getString("input") == "a\"b");
        assert(v.getArray("resolved")[1].getString("input") == "بنادول");
    }

    // ---------- Check: bad input is refused with a clear error ----------
    {
        JsonValue a = parse(api.check("not json"));
        assert(a.get("ok") != nullptr && !isOk(a) && !a.getString("error").empty());
        JsonValue b = parse(api.check("{}"));
        assert(b.get("ok") != nullptr && !isOk(b));

        std::string many = "[";
        for (int i = 0; i < 16; i++) { if (i) many += ","; many += "\"panadol\""; }
        many += "]";
        JsonValue c = parse(api.check(many));                    // 16 names: too many
        assert(c.get("ok") != nullptr && !isOk(c));

        std::string fifteen = "[";
        for (int i = 0; i < 15; i++) { if (i) fifteen += ","; fifteen += "\"panadol\""; }
        fifteen += "]";
        JsonValue d = parse(api.check(fifteen));                 // 15 names: allowed
        assert(isOk(d));
        assert(d.getArray("drugs").size() == 1);
    }

    // ---------- Check: edge cases ----------
    {
        JsonValue e = parse(api.check("[]"));
        assert(isOk(e));
        assert(e.getArray("resolved").empty());
        JsonValue m = parse(api.check(R"json([1,"warfarin",null])json"));   // non-text items are ignored
        assert(isOk(m));
        assert(m.getArray("resolved").size() == 1);
    }

    std::cout << "Api: all tests passed\n";
    return 0;
}