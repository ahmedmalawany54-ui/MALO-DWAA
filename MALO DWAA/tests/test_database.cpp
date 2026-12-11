#include <iostream>
#include <cassert>
#include "../src/DrugDatabase.hpp"

int main() {
    // =====================================================
    // Part 1: the real dataset (data/drugs.json)
    // Run this program from the project root folder.
    // =====================================================
    std::string text, err;
    bool read = DrugDatabase::readFile("data/drugs.json", text);
    assert(read);

    DrugDatabase db;
    bool ok = db.load(text, err);
    assert(ok);
    assert(db.drugCount() == 16);
    assert(db.interactionCount() == 13);
    assert(db.warnings().empty());               // the starter file must be clean
    assert(!db.dataStatus().empty());            // the "needs verification" note is there

    // Every name of the same drug leads to the same id
    int pid = db.findDrug("paracetamol");
    assert(pid >= 0);
    assert(db.findDrug("panadol") == pid);
    assert(db.findDrug("PANADOL  ") == pid);     // capitals + spaces
    assert(db.findDrug("بنادول") == pid);         // Arabic brand
    assert(db.findDrug("باراسيتامول") == pid);    // Arabic ingredient
    assert(db.findDrug("unknown drug") == -1);

    // Franco-Arabic: bnadol -> بنادول -> panadol
    assert(db.findDrug(francoToArabic("bnadol")) == pid);

    // Brand -> active ingredient (HashMap)
    const std::string* ing = db.ingredientOfBrand("panadol");
    assert(ing && *ing == "paracetamol");
    ing = db.ingredientOfBrand("بنادول");
    assert(ing && *ing == "paracetamol");
    assert(db.ingredientOfBrand("paracetamol") == nullptr);  // not a brand
    assert(db.ingredientOfBrand("xyz") == nullptr);

    // Graph: interactions between drugs
    int warf = db.findDrug("coumadin");          // a brand of warfarin
    int asp = db.findDrug("aspirin");
    assert(warf >= 0 && asp >= 0);
    assert(db.getGraph().getSeverity(warf, asp) == 3);
    assert(db.getGraph().getSeverity(asp, warf) == 3);
    assert(db.getGraph().getSeverity(pid, db.findDrug("ibuprofen")) == 0);  // not in dataset

    // The edge points to the full interaction details
    const Graph::Edge* e = db.getGraph().getEdge(warf, asp);
    assert(e != nullptr);
    const Interaction& it = db.interactions()[e->interactionId];
    assert(it.severity == 3);
    assert(!it.summaryEn.empty() && !it.summaryAr.empty());
    assert(!it.actionEn.empty() && !it.actionAr.empty());

    // The starter data must stay marked "not verified"
    for (const Interaction& x : db.interactions()) assert(!x.verified);

    // Trie: autocomplete finds the brand
    auto ac = db.getTrie().autocomplete("pan");
    bool foundPanadol = false;
    for (auto& p : ac) if (p.first == "panadol" && p.second == pid) foundPanadol = true;
    assert(foundPanadol);

    // BK-Tree: a typo still finds the right drug
    auto fuzzy = db.getBKTree().search("panadl", 1);
    bool foundFuzzy = false;
    for (auto& m : fuzzy) if (m.id == pid) foundFuzzy = true;
    assert(foundFuzzy);

    // =====================================================
    // Part 2: bad or unusual input must not crash the loader
    // =====================================================
    {   // not JSON at all
        DrugDatabase d; std::string e;
        assert(!d.load("this is not json", e));
        assert(!e.empty());
    }
    {   // valid JSON but no drugs
        DrugDatabase d; std::string e;
        assert(!d.load("{}", e));
        assert(!e.empty());
    }
    {   // top level is an array instead of an object
        DrugDatabase d; std::string e;
        assert(!d.load("[1,2,3]", e));
    }
    {   // a drug without a name
        DrugDatabase d; std::string e;
        assert(!d.load(R"json({"drugs":[{"brands":["x"]}]})json", e));
    }
    {   // a small valid file; interaction uses a BRAND name; severity is "Major"
        DrugDatabase d; std::string e;
        bool r = d.load(R"json({
            "drugs":[{"name":"a","brands":["x"]},{"name":"b"}],
            "interactions":[{"a":"x","b":"b","severity":"Major"}]
        })json", e);
        assert(r);
        assert(d.drugCount() == 2);
        assert(d.interactionCount() == 1);
        assert(d.getGraph().getSeverity(0, 1) == 3);
        assert(d.interactions()[0].verified == false);   // missing = not verified
        assert(d.interactions()[0].summaryEn.empty());   // missing text = empty
        assert(d.warnings().empty());
        // loading twice is refused
        assert(!d.load("{}", e));
    }
    {   // interaction with an unknown drug -> skipped with a warning
        DrugDatabase d; std::string e;
        bool r = d.load(R"json({
            "drugs":[{"name":"a"},{"name":"b"}],
            "interactions":[{"a":"a","b":"zzz","severity":"major"}]
        })json", e);
        assert(r);
        assert(d.interactionCount() == 0);
        assert(d.warnings().size() == 1);
    }
    {   // bad severity -> skipped; same drug twice -> skipped
        DrugDatabase d; std::string e;
        bool r = d.load(R"json({
            "drugs":[{"name":"a","brands":["x"]},{"name":"b"}],
            "interactions":[
                {"a":"a","b":"b","severity":"scary"},
                {"a":"a","b":"x","severity":"major"}
            ]
        })json", e);
        assert(r);
        assert(d.interactionCount() == 0);
        assert(d.warnings().size() == 2);
    }
    {   // the same brand name used by two drugs -> warning, first one wins
        DrugDatabase d; std::string e;
        bool r = d.load(R"json({
            "drugs":[{"name":"a","brands":["same"]},{"name":"b","brands":["same"]}]
        })json", e);
        assert(r);
        assert(d.findDrug("same") == 0);
        assert(d.warnings().size() == 1);
    }
    {   // a hidden BOM at the start of the file is accepted
        DrugDatabase d; std::string e;
        std::string withBom = "\xEF\xBB\xBF" + std::string(R"json({"drugs":[{"name":"a"}]})json");
        assert(d.load(withBom, e));
        assert(d.drugCount() == 1);
    }

    std::cout << "DrugDatabase: all tests passed\n";
    return 0;
}