#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include "HashMap.hpp"
#include "Trie.hpp"
#include "BKTree.hpp"
#include "Graph.hpp"
#include "Normalizer.hpp"
#include "Json.hpp"

// One drug (the active ingredient) with its brand names.
struct Drug {
    int id;
    std::string name;                    // active ingredient, English
    std::string nameAr;                  // active ingredient, Arabic
    std::vector<std::string> brands;     // English brand names
    std::vector<std::string> brandsAr;   // Arabic brand names
};

// One known interaction between two drugs.
struct Interaction {
    int id;
    int drugA, drugB;                    // drug ids
    int severity;                        // 3 = major, 2 = moderate, 1 = minor
    bool verified;                       // has a pharmacist / source checked it?
    std::string summaryEn, summaryAr;    // what happens
    std::string actionEn, actionAr;      // what to do
};

// Loads the JSON dataset and builds all the data structures from it.
class DrugDatabase {
    std::vector<Drug> drugList;
    std::vector<Interaction> interactionList;
    std::vector<std::string> warningList;   // problems found while loading

    HashMap<int> nameToDrug;                // normalized name -> drug id
    HashMap<std::string> brandToIngredient; // normalized brand -> active ingredient
    Trie trie;                              // autocomplete
    BKTree bk;                              // typo-tolerant search
    Graph graph;                            // interactions between drug ids

    bool loaded;
    std::string version, status;

    // "major" -> 3, "moderate" -> 2, "minor" -> 1, anything else -> 0
    static int severityFromText(const std::string& text) {
        std::string s = normalizeName(text);
        if (s == "major") return 3;
        if (s == "moderate") return 2;
        if (s == "minor") return 1;
        return 0;
    }

    // Register one name (brand or ingredient, any language) for a drug.
    // Returns the normalized key, or "" if the name was empty or already used.
    std::string addName(const std::string& raw, int drugId) {
        std::string key = normalizeName(raw);
        if (key.empty()) return "";
        int* existing = nameToDrug.get(key);
        if (existing) {
            if (*existing != drugId)
                warningList.push_back("Name '" + raw +
                    "' is used by two different drugs; the first one is kept");
            return "";
        }
        nameToDrug.put(key, drugId);
        trie.insert(key, drugId);
        bk.insert(key, drugId);
        return key;
    }

public:
    DrugDatabase() : loaded(false) {}

    // Build everything from the JSON text.
    // Returns false and fills 'error' if the file is unusable.
    bool load(const std::string& jsonText, std::string& error) {
        if (loaded) { error = "database already loaded"; return false; }

        // Some editors add 3 invisible bytes (BOM) at the start: remove them.
        std::string text = jsonText;
        if (text.size() >= 3 && (unsigned char)text[0] == 0xEF &&
            (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF)
            text.erase(0, 3);

        JsonValue root;
        std::string parseError;
        if (!parseJson(text, root, parseError)) {
            error = "Invalid JSON: " + parseError;
            return false;
        }
        if (root.type != JsonValue::Object) {
            error = "The top level of the file must be an object { }";
            return false;
        }

        const JsonValue* meta = root.get("meta");
        if (meta && meta->type == JsonValue::Object) {
            version = meta->getString("version");
            status = meta->getString("status");
        }

        // ----- drugs -----
        const std::vector<JsonValue>& drugsJson = root.getArray("drugs");
        if (drugsJson.empty()) {
            error = "'drugs' is missing or empty";
            return false;
        }
        for (size_t i = 0; i < drugsJson.size(); i++) {
            const JsonValue& dj = drugsJson[i];
            Drug d;
            d.id = static_cast<int>(drugList.size());
            d.name = dj.getString("name");
            if (normalizeName(d.name).empty()) {
                error = "Drug number " + std::to_string(i) + " has no name";
                return false;
            }
            d.nameAr = dj.getString("name_ar");
            for (const JsonValue& b : dj.getArray("brands"))
                if (b.type == JsonValue::String) d.brands.push_back(b.text);
            for (const JsonValue& b : dj.getArray("brands_ar"))
                if (b.type == JsonValue::String) d.brandsAr.push_back(b.text);
            drugList.push_back(d);

            // Active ingredient names (English + Arabic)
            addName(d.name, d.id);
            addName(d.nameAr, d.id);

            // Brand names: each one also points to its active ingredient
            for (const std::string& b : d.brands) {
                std::string key = addName(b, d.id);
                if (!key.empty()) brandToIngredient.put(key, d.name);
            }
            for (const std::string& b : d.brandsAr) {
                std::string key = addName(b, d.id);
                if (!key.empty()) brandToIngredient.put(key, d.name);
            }
        }

        // ----- interactions -----
        const std::vector<JsonValue>& intsJson = root.getArray("interactions");
        for (size_t i = 0; i < intsJson.size(); i++) {
            const JsonValue& ij = intsJson[i];
            std::string label = "Interaction number " + std::to_string(i);

            int a = findDrug(ij.getString("a"));
            int b = findDrug(ij.getString("b"));
            if (a < 0 || b < 0) {
                warningList.push_back(label + " skipped: unknown drug name");
                continue;
            }
            if (a == b) {
                warningList.push_back(label + " skipped: same drug twice");
                continue;
            }
            int sev = severityFromText(ij.getString("severity"));
            if (sev == 0) {
                warningList.push_back(label + " skipped: severity must be major, moderate or minor");
                continue;
            }
            if (graph.hasEdge(a, b))
                warningList.push_back(label + ": this pair appears twice; the later entry wins");

            Interaction it;
            it.id = static_cast<int>(interactionList.size());
            it.drugA = a;
            it.drugB = b;
            it.severity = sev;
            const JsonValue* vf = ij.get("verified");
            it.verified = vf && vf->type == JsonValue::Bool && vf->boolean;
            it.summaryEn = ij.getString("summary_en");
            it.summaryAr = ij.getString("summary_ar");
            it.actionEn = ij.getString("action_en");
            it.actionAr = ij.getString("action_ar");
            interactionList.push_back(it);
            graph.addEdge(a, b, sev, it.id);
        }

        loaded = true;
        return true;
    }

    // Read a whole file into a string (used for local tests).
    static bool readFile(const std::string& path, std::string& text) {
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;
        std::ostringstream ss;
        ss << f.rdbuf();
        text = ss.str();
        return true;
    }

    // Exact lookup of any known name (brand or ingredient, any language,
    // any capitalization). Returns the drug id, or -1.
    int findDrug(const std::string& name) const {
        int* p = nameToDrug.get(normalizeName(name));
        return p ? *p : -1;
    }

    // If 'name' is a brand, returns its active ingredient, otherwise nullptr.
    const std::string* ingredientOfBrand(const std::string& name) const {
        return brandToIngredient.get(normalizeName(name));
    }

    const std::vector<Drug>& drugs() const { return drugList; }
    const std::vector<Interaction>& interactions() const { return interactionList; }
    const std::vector<std::string>& warnings() const { return warningList; }
    const Graph& getGraph() const { return graph; }
    const Trie& getTrie() const { return trie; }
    const BKTree& getBKTree() const { return bk; }
    const std::string& dataVersion() const { return version; }
    const std::string& dataStatus() const { return status; }
    int drugCount() const { return static_cast<int>(drugList.size()); }
    int interactionCount() const { return static_cast<int>(interactionList.size()); }
};