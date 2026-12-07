// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/optionnames.h"

#include "core/theory/chordsymbol.h"

#include <map>

namespace cc::ui
{

/// Option value labels: the data file keeps machine values; the inspector shows short Korean words (user
/// 2026-11-27: the English ones ran past the dock's edge). The title row carries the long name.
namespace
{

/// 5A / 6E as a guitarist says it (user 2026-12-06; spaced "5번 줄" 2026-12-07).
QString rootStringLabel(const std::string &value)
{
    static const std::map<std::string, QString> strings{{"5A", QStringLiteral("5번 줄")},
                                                        {"6E", QStringLiteral("6번 줄")}};
    const auto found = strings.find(value);
    return found == strings.end() ? QString::fromStdString(value) : found->second;
}

} // namespace

QString optionLabel(const std::string &name, const std::string &value)
{
    static const std::map<std::string, QString> labels{
        {"circle5", QStringLiteral("5도권")},
        {"scale", QStringLiteral("스케일")},
        {"off", QStringLiteral("끔")},
        {"on", QStringLiteral("켬")},
        {"diatonic", QStringLiteral("다이어토닉")},
        {"chromatic", QStringLiteral("크로매틱")},
        {"auto", QStringLiteral("자동")},
        {"root", QStringLiteral("기본")},
        {"1st", QStringLiteral("1")},
        {"2nd", QStringLiteral("2")},
        {"up", QStringLiteral("상행")}, // words, not arrows (user 2026-12-04)
        {"down", QStringLiteral("하행")},
    };
    static const std::map<std::string, QString> modeNames{
        {"1", QStringLiteral("이오니안")},
        {"2", QStringLiteral("도리안")},
        {"3", QStringLiteral("프리지안")},
        {"4", QStringLiteral("리디안")},
        {"5", QStringLiteral("믹솔리디안")},
        {"6", QStringLiteral("에올리안")},
        {"7", QStringLiteral("로크리안")},
    };
    if (name == "mode" && modeNames.contains(value)) { // user 2026-11-28: words, not 1..7
        return modeNames.at(value);
    }
    const auto it = labels.find(value);
    if (it != labels.end()) {
        return it->second;
    }
    if (name == "cycle") {
        return QString::fromStdString(value).replace(QLatin1Char('-'), QStringLiteral("·"));
    }
    if (name == "root_on") {
        return rootStringLabel(value);
    }
    return QString::fromStdString(value); // mode 1..7, strings 123..
}

QString optionTitle(const std::string &name)
{
    static const std::map<std::string, QString> titles{
        {"order", QStringLiteral("순서")},
        {"upper", QStringLiteral("어퍼 스트럭처")},
        {"root_on", QStringLiteral("루트 위치")},
        {"mode", QStringLiteral("선법")},
        {"strings", QStringLiteral("줄")},
        {"inversion", QStringLiteral("전위")},
        {"cycle", QStringLiteral("사이클")},
        {"direction", QStringLiteral("방향")},
    };
    const auto it = titles.find(name);
    return it == titles.end() ? QString::fromStdString(name) : it->second;
}

QString keyLabel(std::string_view flatName)
{
    QString label = QString::fromUtf8(flatName.data(), static_cast<qsizetype>(flatName.size()));
    return label.replace(QLatin1Char('b'), QStringLiteral("♭")); // the letter names are upper case
}

QString keyLabel(theory::PitchClass pitchClass)
{
    return keyLabel(theory::flatName(pitchClass));
}

QString chordLabel(std::string_view symbol)
{
    return QString::fromStdString(theory::displayChordSymbol(symbol));
}

} // namespace cc::ui
