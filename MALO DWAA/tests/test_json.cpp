#include <iostream>
#include <cassert>
#include "../src/Json.hpp"

int main() {
    JsonValue v;
    std::string err;

    // ---------- Simple object with all value types ----------
    bool ok = parseJson(R"json({"name":"panadol","severity":3,"ok":true,"none":null})json", v, err);
    assert(ok);
    assert(v.type == JsonValue::Object);
    assert(v.getString("name") == "panadol");
    assert(v.getInt("severity") == 3);
    assert(v.get("ok")->type == JsonValue::Bool && v.get("ok")->boolean == true);
    assert(v.get("none")->type == JsonValue::Null);

    // ---------- Missing key or wrong type -> default value ----------
    assert(v.getString("missing") == "");
    assert(v.getString("missing", "x") == "x");
    assert(v.getInt("name", -1) == -1);          // "name" is a string, not a number
    assert(v.get("missing") == nullptr);

    // ---------- Arabic text (raw UTF-8) ----------
    ok = parseJson(R"json({"ar":"بنادول"})json", v, err);
    assert(ok);
    assert(v.getString("ar") == "بنادول");

    // ---------- Escapes: \n, \", and \u0628 (= ب) ----------
    ok = parseJson(R"json({"x":"line1\nline2 \"q\" \u0628"})json", v, err);
    assert(ok);
    assert(v.getString("x") == "line1\nline2 \"q\" ب");

    // ---------- Arrays and nested objects ----------
    ok = parseJson(R"json({"drugs":[{"id":1,"names":["a","b"]},{"id":2,"names":[]}]})json", v, err);
    assert(ok);
    const std::vector<JsonValue>& drugs = v.getArray("drugs");
    assert(drugs.size() == 2);
    assert(drugs[0].getInt("id") == 1);
    assert(drugs[0].getArray("names").size() == 2);
    assert(drugs[0].getArray("names")[1].text == "b");
    assert(drugs[1].getArray("names").empty());
    assert(v.getArray("nothing").empty());        // missing array -> empty

    // ---------- Numbers ----------
    ok = parseJson("[1, -2.5, 3e2]", v, err);
    assert(ok);
    assert(v.items.size() == 3);
    assert(v.items[0].number == 1);
    assert(v.items[1].number == -2.5);
    assert(v.items[2].number == 300);

    // ---------- Empty containers and extra spaces ----------
    assert(parseJson("  {  }  ", v, err) && v.type == JsonValue::Object);
    assert(parseJson("[]", v, err) && v.type == JsonValue::Array);

    // ---------- Invalid JSON must be rejected with an error message ----------
    const char* bad[] = {
        "",                    // nothing
        "{\"a\": }",           // missing value
        "[1,2",                // array not closed
        "{\"a\" 1}",           // missing ':'
        "[1] x",               // extra text after the JSON
        "{\"a\":1,}",          // trailing comma
        "[1,]",                // trailing comma
        "{\"a\":\"abc}"        // string not closed
    };
    for (const char* b : bad) {
        std::string e;
        JsonValue tmp;
        assert(!parseJson(b, tmp, e));
        assert(!e.empty());
    }

    std::cout << "Json: all tests passed\n";
    return 0;
}