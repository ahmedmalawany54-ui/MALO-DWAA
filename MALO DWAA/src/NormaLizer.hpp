#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include "BKTree.hpp"   // we reuse utf8ToCodePoints from here

// Write one Unicode code point into a UTF-8 string.
inline void appendUtf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

// Cleans a name so different spellings become the same text:
//  - lowercase English
//  - remove Arabic diacritics (tashkeel) and tatweel
//  - unify alef forms, ya, ta marbuta, hamza-on-waw/ya
//  - any other symbol becomes one space, extra spaces are removed
inline std::string normalizeName(const std::string& s) {
    std::vector<uint32_t> cps = utf8ToCodePoints(s);
    std::string out;
    bool lastSpace = true;                 // true = no space needed at the start

    for (uint32_t cp : cps) {
        // Skip tashkeel (fatha, damma, shadda...) and tatweel
        if ((cp >= 0x064B && cp <= 0x0652) || cp == 0x0670 || cp == 0x0640)
            continue;

        // Unify Arabic letter forms
        if (cp == 0x0623 || cp == 0x0625 || cp == 0x0622 || cp == 0x0671)
            cp = 0x0627;                   // أ إ آ ٱ  ->  ا
        else if (cp == 0x0649) cp = 0x064A; // ى -> ي
        else if (cp == 0x0629) cp = 0x0647; // ة -> ه
        else if (cp == 0x0624) cp = 0x0648; // ؤ -> و
        else if (cp == 0x0626) cp = 0x064A; // ئ -> ي

        // English uppercase -> lowercase
        if (cp >= 'A' && cp <= 'Z') cp += 32;

        bool isLetter = (cp >= 'a' && cp <= 'z') ||
                        (cp >= '0' && cp <= '9') ||
                        (cp >= 0x0621 && cp <= 0x064A);
        if (isLetter) {
            appendUtf8(out, cp);
            lastSpace = false;
        } else if (!lastSpace) {           // any other symbol -> single space
            out += ' ';
            lastSpace = true;
        }
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// True if the text is written with English letters and has no Arabic letters.
inline bool isFranco(const std::string& s) {
    bool hasLatin = false;
    for (uint32_t cp : utf8ToCodePoints(s)) {
        if (cp >= 0x0600 && cp <= 0x06FF) return false;
        if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) hasLatin = true;
    }
    return hasLatin;
}

// Franco-Arabic (Arabizi) -> Arabic letters.
//   bnadol -> بنادول      shay -> شاي      7ob -> حوب
// It is only a guess (Franco is not exact), so the app also uses the
// BK-Tree afterwards to find the closest real name.
inline std::string francoToArabic(const std::string& input) {
    std::string s = normalizeName(input);  // lowercase + cleaned
    std::string out;
    size_t i = 0;

    while (i < s.size()) {
        // Two-letter combinations first
        if (i + 1 < s.size()) {
            std::string two = s.substr(i, 2);
            const char* r = nullptr;
            if (two == "sh") r = "ش";
            else if (two == "kh") r = "خ";
            else if (two == "gh") r = "غ";
            else if (two == "th") r = "ث";
            else if (two == "ch") r = "تش";
            else if (two == "ph") r = "ف";
            else if (two == "ee") r = "ي";
            else if (two == "oo") r = "و";
            if (r) { out += r; i += 2; continue; }
        }

        char c = s[i];
        const char* r = nullptr;
        switch (c) {
            case 'a': r = "ا"; break;   case 'b': r = "ب"; break;
            case 'c': r = "ك"; break;   case 'd': r = "د"; break;
            case 'e': r = "ي"; break;   case 'f': r = "ف"; break;
            case 'g': r = "ج"; break;   case 'h': r = "ه"; break;
            case 'i': r = "ي"; break;   case 'j': r = "ج"; break;
            case 'k': r = "ك"; break;   case 'l': r = "ل"; break;
            case 'm': r = "م"; break;   case 'n': r = "ن"; break;
            case 'o': r = "و"; break;   case 'p': r = "ب"; break;
            case 'q': r = "ق"; break;   case 'r': r = "ر"; break;
            case 's': r = "س"; break;   case 't': r = "ت"; break;
            case 'u': r = "و"; break;   case 'v': r = "ف"; break;
            case 'w': r = "و"; break;   case 'x': r = "كس"; break;
            case 'y': r = "ي"; break;   case 'z': r = "ز"; break;
            default: break;
        }

        // Franco digits are letters ONLY when a letter follows them
        // (so "7ob" works, but the "500" in "panadol 500" stays a number).
        bool nextIsLetter = (i + 1 < s.size()) && s[i + 1] >= 'a' && s[i + 1] <= 'z';
        if (!r && nextIsLetter) {
            switch (c) {
                case '2': r = "ا"; break;  case '3': r = "ع"; break;
                case '5': r = "خ"; break;  case '6': r = "ط"; break;
                case '7': r = "ح"; break;  case '8': r = "غ"; break;
                case '9': r = "ق"; break;
                default: break;
            }
        }

        if (r) out += r;
        else out += c;                     // space or number: keep as it is
        i++;
    }
    return out;
}