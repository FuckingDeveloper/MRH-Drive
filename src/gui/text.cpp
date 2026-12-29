// SPDX-License-Identifier: MPL-2.0
#include "nbt/gui/text.hpp"

namespace nbt {
namespace gui {

static bool russian;
static const char *const ru[] = {
#include "text_ru.inc"
};
static_assert(sizeof(ru) / sizeof(*ru) == kTextCount, "Russian catalog");
static_assert(model::kLanguageCount == ui::kLanguages + 1 &&
                  static_cast<int>(model::LangZh) == ui::kChinese &&
                  static_cast<int>(model::LangJa) == ui::kJapanese,
              "model::Language follows nbt::ui::Language");

model::Language currentLanguage() {
    return russian ? model::LangRu : static_cast<model::Language>(ui::language());
}

void setCurrentLanguage(model::Language language) {
    if (model::languageCode(language)) {
        russian = language == model::LangRu;
        ui::set_language(russian ? ui::kEnglish : static_cast<ui::Language>(language));
    }
}

const char *text(TextId id) {
    return textIn(currentLanguage(), id);
}

const char *textIn(model::Language language, TextId id) {
    if (language == model::LangRu && static_cast<unsigned>(id) < kTextCount) {
        return ru[id];
    }
    return ui::text_in(kTexts, static_cast<unsigned>(id), static_cast<ui::Language>(language));
}

void textf(char *out, size_t size, TextId id, const char *a, const char *b) {
    ui::textf(out, size, text(id), a, b);
}

void utf8TrimEnd(char *s) {
    ui::utf8_trim_end(s);
}

size_t utf8Fit(const char *s, size_t max, size_t columns) {
    return ui::utf8_fit(s, max, columns);
}

} // namespace gui
} // namespace nbt
