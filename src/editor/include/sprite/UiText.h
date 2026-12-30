// Small runtime UI string localisation for the desktop frontends.
//
// English source strings are the lookup keys. The active language is selected
// by UNI2_UI_LANG (en, pt-BR / pt, es) or, when unset, by LC_ALL / LANG
// starting with "pt" or "es"; the default is English. Missing translations
// fall back to the English source string.
#ifndef UNI2_EDITOR_UI_TEXT_H
#define UNI2_EDITOR_UI_TEXT_H

#include <string>

namespace uni2 {
namespace ui {

// Returns the translated string for the active language. The returned pointer
// points to static storage valid for the lifetime of the process.
const char* text(const char* english);

// Active language code: "en", "pt-BR" or "es".
const char* language();

// Lightweight proxy so a translated string can be used both where a
// const char* and where a std::string is expected, and with operator+.
class UiString
{
public:
	explicit UiString(const char* english) : value_(text(english)) {}

	operator const char*() const { return value_.c_str(); }
	operator std::string() const { return value_; }
	const std::string& str() const { return value_; }

private:
	std::string value_;
};

inline std::string operator+(const UiString& a, const std::string& b) { return a.str() + b; }
inline std::string operator+(const UiString& a, const char* b) { return a.str() + std::string(b != nullptr ? b : ""); }
inline std::string operator+(const UiString& a, const UiString& b) { return a.str() + b.str(); }
inline std::string operator+(const std::string& a, const UiString& b) { return a + b.str(); }
inline std::string operator+(const char* a, const UiString& b) { return std::string(a != nullptr ? a : "") + b.str(); }
inline std::string& operator+=(std::string& a, const UiString& b) { a += b.str(); return a; }

} // namespace ui
} // namespace uni2

#define ui(english) ::uni2::ui::UiString(english)

#endif
