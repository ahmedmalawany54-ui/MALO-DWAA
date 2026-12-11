#include <iostream>
#include <cassert>
#include "../src/Engine.hpp"

// Helper: is 's' inside the list?
bool hasText(const std::vector<std::string>& v, const std::string& s) {
    for (const std::string& x : v) if (x == s) return true;
    return false;
}

int main() {
    // ---------- Load the real dataset (run from the project root) ----------
    std::string text, err;
    bool read = DrugDatabase::readFile("data/drugs.json", text);
    assert(read);
    DrugDatabase db;
    bool loaded = db.load(text, err);
    assert(loaded);

    int para = db.findDrug("paracetamol");
    int warf = db.findDrug("warfarin");
    int asp = db.findDrug("aspirin");
    int ibu = db.findDrug("ibuprofen");
    int dic = db.findDrug("diclofenac");

    // =====================================================
    // allowedTypos: short names get fewer typos
    // =====================================================
    assert(allowedTypos("abc") == 0);
    assert(allowedTypos("abcd") == 1);
    assert(allowedTypos("abcde") == 1);
    assert(allowedTypos("abcdef") == 2);
    assert(allowedTypos("abcdefghi") == 2);
    assert(allowedTypos("abcdefghij") == 3);
    assert(allowedTypos("بنادول") == 2);      // letters are counted, not bytes

    // =====================================================
    // resolveName: understanding ONE typed name
    // =====================================================
    {   // exact
        Resolved r = resolveName(db, "Panadol ");
        assert(r.kind == MatchKind::Exact);
        assert(r.drugId == para);
        assert(r.matchedName == "panadol");
    }
    {   // Arabic brand, exact
        Resolved r = resolveName(db, "بنادول");
        assert(r.kind == MatchKind::Exact && r.drugId == para);
    }
    {   // Franco-Arabic: bnadol -> بنادول
        Resolved r = resolveName(db, "bnadol");
        assert(r.kind == MatchKind::Franco);
        assert(r.drugId == para);
    }
    {   // spelling mistake in English: panadl -> panadol
        Resolved r = resolveName(db, "panadl");
        assert(r.kind == MatchKind::Fuzzy);
        assert(r.drugId == para);
        assert(r.distance == 1);
        assert(r.matchedName == "panadol");
    }
    {   // spelling mistake in Arabic: بنادل -> بنادول
        Resolved r = resolveName(db, "بنادل");
        assert(r.kind == MatchKind::Fuzzy && r.drugId == para);
    }
    {   // Franco + spelling mistake: bnadl -> بنادل -> بنادول
        Resolved r = resolveName(db, "bnadl");
        assert(r.kind == MatchKind::Fuzzy);
        assert(r.drugId == para);
        assert(r.matchedName == "بنادول");
    }
    {   // very short names are NOT corrected (too risky)
        Resolved r = resolveName(db, "adl");      // "adol" is 1 edit away
        assert(r.kind == MatchKind::NotFound && r.drugId == -1);
    }
    {   // nonsense
        Resolved r = resolveName(db, "xyzxyzxyz");
        assert(r.kind == MatchKind::NotFound && r.drugId == -1);
        assert(r.suggestions.empty());
    }
    {   // empty input
        assert(resolveName(db, "").drugId == -1);
        assert(resolveName(db, "   ").drugId == -1);
    }

    // =====================================================
    // Ambiguous typo: two drugs equally close -> do NOT guess
    // =====================================================
    {
        DrugDatabase d; std::string e;
        bool ok = d.load(R"json({"drugs":[{"name":"abcdef"},{"name":"abcdeg"}]})json", e);
        assert(ok);
        Resolved r = resolveName(d, "abcdez");    // 1 edit from BOTH
        assert(r.kind == MatchKind::NotFound);
        assert(r.drugId == -1);
        assert(r.suggestions.size() == 2);
        assert(hasText(r.suggestions, "abcdef"));
        assert(hasText(r.suggestions, "abcdeg"));
    }

    // =====================================================
    // checkDrugs: the full check
    // =====================================================
    {   // one major pair
        CheckReport rep = checkDrugs(db, {"warfarin", "aspirin"});
        assert(rep.resolved.size() == 2);
        assert(rep.drugIds.size() == 2);
        assert(rep.warnings.size() == 1);
        assert(rep.warnings[0].severity == 3);
        const Interaction& it = db.interactions()[rep.warnings[0].interactionId];
        assert(!it.summaryEn.empty() && !it.summaryAr.empty());
        assert(rep.noInteraction.empty());
        assert(rep.groups.empty());
        assert(rep.sameIngredient.empty());
    }
    {   // a pair that is NOT in the dataset is reported as "nothing found"
        CheckReport rep = checkDrugs(db, {"panadol", "brufen"});
        assert(rep.warnings.empty());
        assert(rep.noInteraction.size() == 1);
        assert(rep.groups.empty());
    }
    {   // ranking: major first, then moderate; one pair has no interaction
        CheckReport rep = checkDrugs(db, {"warfarin", "aspirin", "paracetamol"});
        assert(rep.warnings.size() == 2);
        assert(rep.warnings[0].severity == 3);
        assert(rep.warnings[1].severity == 2);
        assert(rep.noInteraction.size() == 1);   // aspirin + paracetamol
        assert(rep.groups.empty());              // not every pair interacts
    }
    {   // a risky group of 3 (DFS), ranked pairs (Max-Heap)
        CheckReport rep = checkDrugs(db, {"warfarin", "aspirin", "ibuprofen"});
        assert(rep.drugIds.size() == 3);
        assert(rep.warnings.size() == 3);
        for (size_t i = 1; i < rep.warnings.size(); i++)
            assert(rep.warnings[i - 1].severity >= rep.warnings[i].severity);
        assert(rep.warnings[0].severity == 3 && rep.warnings[1].severity == 3);
        assert(rep.warnings[2].severity == 2);
        // same severity: the earlier interaction in the file comes first
        assert(rep.warnings[0].interactionId < rep.warnings[1].interactionId);
        assert(rep.groups.size() == 1);
        assert(rep.groups[0].drugs.size() == 3);
        assert(rep.groups[0].totalSeverity == 8);
        assert(rep.groups[0].maxSeverity == 3);
    }
    {   // 4 drugs that all interact -> ONE group of 4
        CheckReport rep = checkDrugs(db, {"warfarin", "aspirin", "ibuprofen", "diclofenac"});
        assert(rep.warnings.size() == 6);
        assert(rep.groups.size() == 1);
        assert(rep.groups[0].drugs.size() == 4);
        assert(rep.groups[0].pairCount == 6);
        assert(rep.groups[0].totalSeverity == 15);
    }
    {   // the same drug typed in 3 different ways is detected
        CheckReport rep = checkDrugs(db, {"panadol", "بنادول", "paracetamol"});
        assert(rep.drugIds.size() == 1);
        assert(rep.sameIngredient.size() == 2);
        assert(rep.warnings.empty());
        assert(rep.noInteraction.empty());
    }
    {   // mixed languages: Arabic brand + Arabic ingredient + Franco
        CheckReport rep = checkDrugs(db, {"كومادين", "اسبرين", "bnadol"});
        assert(rep.drugIds.size() == 3);
        assert(rep.resolved[2].kind == MatchKind::Franco);
        assert(rep.warnings.size() == 2);        // warfarin+aspirin, warfarin+paracetamol
        assert(rep.noInteraction.size() == 1);   // aspirin+paracetamol
    }
    {   // an unknown name does not break the rest of the check
        CheckReport rep = checkDrugs(db, {"panadol", "xyzxyzxyz", "brufen"});
        assert(rep.resolved.size() == 3);
        assert(rep.resolved[1].drugId == -1);
        assert(rep.drugIds.size() == 2);
        assert(rep.noInteraction.size() == 1);
    }
    {   // empty input
        CheckReport rep = checkDrugs(db, {});
        assert(rep.resolved.empty() && rep.drugIds.empty());
        assert(rep.warnings.empty() && rep.groups.empty());
    }
    {   // a single drug: nothing to compare
        CheckReport rep = checkDrugs(db, {"warfarin"});
        assert(rep.drugIds.size() == 1);
        assert(rep.warnings.empty() && rep.noInteraction.empty());
    }

    (void)warf; (void)asp; (void)ibu; (void)dic;   // (kept for readability)
    std::cout << "Engine: all tests passed\n";
    return 0;
}