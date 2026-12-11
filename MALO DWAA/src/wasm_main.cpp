// Bridge between JavaScript and our C++ code (compiled with Emscripten).
// JavaScript can only call plain C functions, so each function here is a
// thin wrapper around a method of PharmaApi.
#include <string>
#include <emscripten/emscripten.h>
#include "Api.hpp"

static PharmaApi api;        // the one and only API object
static std::string answer;   // keeps the last answer alive, so JS can read it

// Turn a possibly-null C string into a std::string.
static std::string toStr(const char* s) { return s ? std::string(s) : std::string(); }

extern "C" {

// Load the dataset (JSON text). Returns 1 on success, 0 on failure.
// Call it once, when the page starts.
EMSCRIPTEN_KEEPALIVE
int pg_init(const char* jsonText) {
    return api.init(toStr(jsonText)) ? 1 : 0;
}

// The reason why pg_init failed.
EMSCRIPTEN_KEEPALIVE
const char* pg_last_error() {
    answer = api.error();
    return answer.c_str();
}

// Dataset information (drug count, version, status...) as JSON.
EMSCRIPTEN_KEEPALIVE
const char* pg_info() {
    answer = api.info();
    return answer.c_str();
}

// Suggestions while typing. Returns a JSON array.
EMSCRIPTEN_KEEPALIVE
const char* pg_autocomplete(const char* prefix, int limit) {
    if (limit < 1) limit = 1;
    if (limit > 20) limit = 20;
    answer = api.autocomplete(toStr(prefix), static_cast<size_t>(limit));
    return answer.c_str();
}

// Check drugs. Input: JSON array of names. Output: JSON report.
EMSCRIPTEN_KEEPALIVE
const char* pg_check(const char* namesJson) {
    answer = api.check(toStr(namesJson));
    return answer.c_str();
}

} // extern "C"