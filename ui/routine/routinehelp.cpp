// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/routinehelp.h"

#include "ui/theme/icons.h"

#include <QToolButton>
#include <QWhatsThis>

#include <map>

namespace cc::ui
{

namespace
{

const std::map<std::string, QString> &optionTexts()
{
    // Module 01/02 options: routine-spec.md 2.1 / 2.6 / 4.1 / 4.2 / 4.3 and routine-tips.md 2.2 / 2.3
    static const std::map<std::string, QString> texts{
        {"order",
         QStringLiteral("코드 순서입니다. 5도권은 루트가 4도씩 올라갑니다(I, IV, vii, iii, vi, ii, V). 스탠다드 진행은 "
                        "대부분 이 순서입니다. 스케일은 한 음씩 올라갑니다(I, ii, iii).")},
        {"upper",
         QStringLiteral(
             "쉘 위에 1번줄과 2번줄로 두 음을 더 얹습니다. 다이어토닉 루프는 5도와 9도, 세컨더리 도미넌트는 9도와 "
             "13도입니다. 루트를 숨기면 남는 네 음이 3도 위 코드의 드랍 2가 됩니다(Cmaj9에서 루트를 빼면 Em7). "
             "세컨더리 도미넌트의 다이어토닉은 키 안의 음으로, 크로매틱은 마이너로 갈 때 b9와 b13으로 얹습니다.")},
        {"drop2",
         QStringLiteral("루트 숨김과 어퍼 켬을 한 번에 켭니다. 남는 네 음이 3도 위 코드의 드랍 2가 되고, 그 코드 "
                        "이름이 지판 위에 나옵니다. 루트나 어퍼를 따로 바꾸면 꺼집니다.")},
        {"mode",
         QStringLiteral("대각선 폼의 선법입니다. 선법이 바뀌어도 운지는 같고 시작음만 다릅니다. 요일 루틴은 오늘 "
                        "선법을 미리 정합니다.")},
        {"root_on", QStringLiteral("폼의 루트를 놓는 줄입니다. 5번줄과 6번줄은 폼이 다릅니다.")},
    };
    return texts;
}

// Module 03 options (routine-spec.md 3.1, routine-tips.md 3).
const std::map<std::string, QString> &triadOptionTexts()
{
    static const std::map<std::string, QString> texts{
        {"strings",
         QStringLiteral("트라이어드를 놓는 이웃한 세 줄입니다. 1번이 가장 높은 줄입니다. 원본 루틴은 1·2·3번줄만 썼고, "
                        "여기서는 네 세트 모두 됩니다.")},
        {"inversion",
         QStringLiteral("맨 아래 음입니다. 기본은 루트, 1은 3도, 2는 5도입니다. 자동은 C가 3~5프렛에 오도록 키와 줄에 "
                        "맞춰 고릅니다. 개방현은 쓰지 않습니다.")},
        {"cycle",
         QStringLiteral("다음 트라이어드까지 가는 음정입니다. 2·7은 세 음이 함께 움직여 모양 외우기에 맞습니다. 3·6은 "
                        "두 음을 두고 한 음만 움직입니다. 4·5는 실제 곡 진행에 가장 가깝습니다.")},
        {"direction", QStringLiteral("사이클 방향입니다. 상행은 2·6·4도씩, 하행은 7·3·5도씩 갑니다.")},
    };
    return texts;
}

// Fretboard display segments and the key grid in the inspector (not mode options).
const std::map<std::string, QString> &displayTexts()
{
    static const std::map<std::string, QString> texts{
        {"label",
         QStringLiteral("점의 글자입니다. 도수는 코드 안의 역할(R, 3, 7), 음이름은 실제 음(C, E, B)입니다. 역할을 익힐 "
                        "때는 도수, 지판 자리를 외울 때는 음이름이 맞습니다.")},
        {"color",
         QStringLiteral("점 색의 기준입니다. 코드별은 코드 하나가 한 색이라 코드 변화가 보입니다. 도수별은 루트가 늘 "
                        "같은 색이라 역할이 보입니다.")},
        {"root",
         QStringLiteral("루트 표시입니다. 숨김은 쉘만 남깁니다(베이스가 있는 밴드에서 기타가 내는 소리). 루트만은 폼 "
                        "위치 확인용입니다. 숨긴 음은 재생에서도 빠집니다.")},
        {"keys",
         QStringLiteral("오늘 연주할 키입니다. 누르면 지판과 악보가 그 키로 바뀝니다. 요일 루틴은 오늘 키 두 개를 미리 "
                        "정합니다.")},
    };
    return texts;
}

// Module lines: the playing situation first, then what the module gives (routine-tips.md section 7).
const std::map<std::string, QString> &moduleTexts()
{
    static const std::map<std::string, QString> texts{
        {"01",
         QStringLiteral(
             "한 포지션에 갇히면 프레이즈가 늘 같은 자리에서 끊깁니다. 대각선 스케일은 3음 그룹과 4음 그룹을 번갈아 "
             "밟으며 지판을 비스듬히 건너갑니다. 스케일 암기보다 지금 지판의 어느 자리에 있는지 아는 연습입니다.")},
        {"02",
         QStringLiteral("밴드에서는 베이스가 루트를 치므로 기타는 3도와 7도를 잡습니다. 이 두 음만 잡으면 코드가 바뀔 "
                        "때 손가락 하나가 반음만 움직입니다. 위에 두 음을 더 얹으면 드랍 2 보이싱입니다. 빅밴드에서 "
                        "멜로디 아래에 화음을 깔 때 쓰는 모양입니다.")},
        {"03",
         QStringLiteral("4도 진행은 손에 익어 있지만 2도나 3도 진행에서는 코드가 바뀌는 자리에서 손이 멈춥니다. 세 줄 "
                        "위에서 트라이어드를 사이클로 이어 그 막힘을 없앱니다. 버클리 기타과 매 학기 실기 과제입니다. "
                        "사이클, 줄, 전위 중 하루에 한 가지만 바꿉니다.")},
    }; // 04 라인 text lives in routine-tips.md section 7 until the module returns (TODO.md)
    return texts;
}

// Mode lines, same shape.
const std::map<std::string, QString> &modeTexts()
{
    static const std::map<std::string, QString> texts{
        {"diagonal",
         QStringLiteral("루트를 6번줄에 두면 미파솔라, 5번줄에 두면 시도레로 시작합니다. 두 폼을 합치면 지판 "
                        "전체입니다. 선법이 바뀌어도 운지는 같고 시작음만 다릅니다.")},
        {"diatonic-loop",
         QStringLiteral(
             "한 키의 코드 일곱 개를 5도권으로 한 바퀴 돕니다. Autumn Leaves와 Fly Me to the Moon이 이 한 바퀴 안에 "
             "있습니다. 지금 코드가 토닉인지 넌토닉인지 소리 내어 말하면 긴장이 풀리는 자리가 들립니다.")},
        {"secondary-dominant",
         QStringLiteral("스탠다드에는 키 밖의 세븐스 코드가 자주 나옵니다(C 키에서 Dm7 앞에 Am7 대신 A7). 키 안의 "
                        "코드를 세븐스로 바꿔도 쉘에서는 3도 하나만 반음 올라갑니다. 손가락 하나만 옮기면 됩니다. "
                        "달라진 음은 지판에 테두리로 표시합니다.")},
        {"closed",
         QStringLiteral("이웃한 세 줄에 한 음씩 놓는 트라이어드입니다. 2·7 사이클은 세 음이 함께 움직여 모양 외우기에 "
                        "맞습니다. 3·6과 4·5는 공통음을 두고 나머지만 움직여 실제 곡 진행에 가깝습니다. 2·7이 익은 뒤 "
                        "다른 사이클로 넘어갑니다.")},
        {"open",
         QStringLiteral("클로즈드의 가운데 음을 한 옥타브 올린 보이싱입니다. 줄 하나를 건너뛰어 소리가 넓게 퍼집니다. "
                        "비워 둔 3번줄에 7도를 넣으면 드랍 2가 됩니다.")},
    };
    return texts;
}

QString lookup(const std::map<std::string, QString> &texts, const std::string &key)
{
    const auto it = texts.find(key);
    return it == texts.end() ? QString() : it->second;
}

} // namespace

QString optionHelp(const std::string &name)
{
    for (const auto *texts : {&optionTexts(), &triadOptionTexts(), &displayTexts()}) {
        const QString text = lookup(*texts, name);
        if (!text.isEmpty()) {
            return text;
        }
    }
    return {};
}

QString moduleHelp(const std::string &moduleId)
{
    return lookup(moduleTexts(), moduleId);
}

QString modeHelp(const std::string &modeId)
{
    return lookup(modeTexts(), modeId);
}

QToolButton *helpButton(const QString &subject, const QString &text, const Theme &theme, QWidget *parent)
{
    auto *button = new QToolButton(parent);
    button->setIcon(Icons(theme).icon(QStringLiteral("circle-question-mark")));
    button->setAutoRaise(true);
    button->setToolTip(QStringLiteral("설명"));
    button->setAccessibleName(QStringLiteral("%1 도움말").arg(subject));
    setHelpText(button, text);
    QObject::connect(button, &QToolButton::clicked, button, [button] {
        QWhatsThis::showText(button->mapToGlobal(QPoint(0, button->height())),
                             button->property("helpText").toString(),
                             button);
    });
    return button;
}

void setHelpText(QToolButton *button, const QString &text)
{
    button->setProperty("helpText", text);
}

QString firstSentence(const QString &text)
{
    static const QString stop = QStringLiteral("다.");
    const qsizetype at = text.indexOf(stop);
    return at < 0 ? text : text.left(at + stop.size());
}

} // namespace cc::ui
