#include <iostream>
#include <cassert>
#include "../src/Normalizer.hpp"

int main() {
    // ---------- normalizeName: English ----------
    assert(normalizeName("PANADOL") == "panadol");
    assert(normalizeName("  Panadol  ") == "panadol");
    assert(normalizeName("Co-Amoxiclav") == "co amoxiclav");
    assert(normalizeName("") == "");

    // ---------- normalizeName: Arabic ----------
    assert(normalizeName("إسبرين") == "اسبرين");      // hamza under alef
    assert(normalizeName("أسبرين") == "اسبرين");      // hamza above alef
    assert(normalizeName("آسبرين") == "اسبرين");      // alef madda
    assert(normalizeName("حبة") == "حبه");            // ta marbuta -> ha
    assert(normalizeName("على") == "علي");            // alef maqsura -> ya
    assert(normalizeName("بَنَادُول") == "بنادول");   // remove tashkeel
    assert(normalizeName("بنـــادول") == "بنادول");   // remove tatweel

    // ---------- isFranco ----------
    assert(isFranco("bnadol") == true);
    assert(isFranco("بنادول") == false);
    assert(isFranco("500") == false);

    // ---------- francoToArabic ----------
    assert(francoToArabic("bnadol") == "بنادول");
    assert(francoToArabic("panadol") == "بانادول");
    assert(francoToArabic("brufen") == "بروفين");
    assert(francoToArabic("cataflam") == "كاتافلام");
    assert(francoToArabic("shay") == "شاي");
    assert(francoToArabic("7ob") == "حوب");
    assert(francoToArabic("BNADOL") == "بنادول");              // uppercase
    assert(francoToArabic("panadol 500") == "بانادول 500");    // number stays a number

    // ---------- The real goal ----------
    // A Franco spelling ends up very close to the real Arabic brand name.
    assert(francoToArabic("bnadol") == normalizeName("بنادول"));
    assert(levenshtein(francoToArabic("panadol"), "بنادول") == 1);

    std::cout << "Normalizer: all tests passed\n";
    return 0;
}