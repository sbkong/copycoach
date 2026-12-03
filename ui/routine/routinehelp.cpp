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
         QStringLiteral("코드를 도는 순서를 고릅니다. 5도권은 I, IV, vii, iii, vi, ii, V, I 순서로 "
                        "루트가 4도씩 올라갑니다. 스탠다드 진행은 대부분 이 순서입니다. "
                        "스케일 순서는 I, ii, iii처럼 한 음씩 올라갑니다.")},
        {"upper",
         QStringLiteral("쉘 위에 1번줄과 2번줄로 두 음을 더 얹습니다. 얹는 음은 다이어토닉 "
                        "루프에서는 5도와 9도, 세컨더리 도미넌트에서는 9도와 13도입니다. "
                        "루트를 숨기면 남는 네 음이 3도 위 코드의 드랍 2가 됩니다. Cmaj9에서 "
                        "루트를 빼면 Em7이 되는 것과 같습니다. 세컨더리 도미넌트에서 "
                        "다이어토닉은 키 안의 음으로 얹고, 크로매틱은 마이너 코드로 갈 때 "
                        "b9와 b13으로 얹습니다.")},
        {"drop2",
         QStringLiteral("루트 숨김과 어퍼 켬을 한 번에 켜는 스위치입니다. 그러면 남는 네 음이 "
                        "3도 위 코드의 드랍 2가 되고, 그 코드 이름이 지판 위 캡션에 나옵니다. "
                        "루트나 어퍼를 따로 바꾸면 이 스위치는 꺼집니다.")},
        {"mode",
         QStringLiteral("대각선 폼을 연주할 선법을 고릅니다. 선법을 바꿔도 운지는 같고 "
                        "시작하는 음만 달라집니다. 요일 루틴을 쓰면 오늘의 선법이 자동으로 "
                        "정해집니다.")},
        {"root_on",
         QStringLiteral("폼의 루트를 5번줄에 둘지 6번줄에 둘지 고릅니다. 줄이 바뀌면 폼 "
                        "전체가 바뀝니다.")},
    };
    return texts;
}

// Module 03 options (routine-spec.md 3.1, routine-tips.md 3).
const std::map<std::string, QString> &triadOptionTexts()
{
    static const std::map<std::string, QString> texts{
        {"strings",
         QStringLiteral("트라이어드를 놓을 이웃한 세 줄입니다. 1번이 가장 높은 줄입니다. 원본 "
                        "루틴은 1·2·3번줄만 썼지만 여기서는 네 세트를 모두 열어 두었습니다.")},
        {"inversion",
         QStringLiteral("맨 아래에 오는 음을 정합니다. 기본은 루트가, 1은 3도가, 2는 5도가 맨 "
                        "아래에 옵니다. 자동은 C가 3~5프렛 근처에 오도록 키와 줄에 맞춰 "
                        "고릅니다. 개방현은 쓰지 않습니다.")},
        {"cycle",
         QStringLiteral("다음 트라이어드로 몇 도씩 갈지 정합니다. 2·7은 2도씩 가고, 세 음이 "
                        "함께 움직여 모양을 외우기에 좋습니다. 3·6은 3도씩 가고, 두 음은 "
                        "그대로 둔 채 한 음만 움직입니다. 4·5는 4도씩 가고, 실제 곡 진행에 "
                        "가장 가깝습니다. 낯선 사이클에서 손이 멈추는 자리를 없애는 것이 이 "
                        "연습의 목적입니다.")},
        {"direction",
         QStringLiteral("사이클을 올라갈지 내려갈지 정합니다. 위로는 2·6·4도씩, 아래로는 "
                        "7·3·5도씩 갑니다. 내려가기는 올라가기의 반대 순서입니다.")},
    };
    return texts;
}

// Fretboard display segments and the key grid in the inspector (not mode options).
const std::map<std::string, QString> &displayTexts()
{
    static const std::map<std::string, QString> texts{
        {"label",
         QStringLiteral("점에 쓰는 글자를 정합니다. 도수는 코드 안에서의 역할(R, 3, 7)이고, "
                        "음이름은 실제 음(C, E, B)입니다. 코드가 바뀌어도 같은 역할을 찾는 "
                        "연습에는 도수가, 지판의 음 자리를 외우는 연습에는 음이름이 "
                        "맞습니다.")},
        {"color",
         QStringLiteral("점 색을 코드별로 칠할지 도수별로 칠할지 정합니다. 코드별은 코드 "
                        "하나가 한 색이라 코드가 바뀌는 것이 보입니다. 도수별은 루트가 늘 "
                        "같은 색이라 코드가 바뀌어도 역할이 보입니다.")},
        {"root",
         QStringLiteral("루트를 보일지 숨길지 정합니다. 숨김은 쉘만 남깁니다. 베이스가 있는 "
                        "밴드에서 기타가 실제로 내는 소리입니다. 루트만은 루트 자리만 남겨서 "
                        "폼의 위치를 확인할 때 씁니다. 숨긴 음은 재생할 때도 울리지 않습니다.")},
        {"keys",
         QStringLiteral("오늘 연주할 키입니다. 하나를 누르면 지판과 타임라인이 그 키로 "
                        "바뀝니다. 요일 루틴을 쓰면 오늘의 키가 미리 골라져 있습니다.")},
    };
    return texts;
}

// Module lines: the playing situation first, then what the module gives (routine-tips.md section 7).
const std::map<std::string, QString> &moduleTexts()
{
    static const std::map<std::string, QString> texts{
        {"01",
         QStringLiteral("솔로를 하다 보면 한 포지션에 갇히기 쉽습니다. 그러면 프레이즈가 늘 "
                        "같은 자리에서 끊깁니다. 대각선 스케일은 그 포지션을 벗어나는 "
                        "연습입니다. 3음 그룹과 4음 그룹을 번갈아 밟으면서 지판을 비스듬히 "
                        "건너갑니다. 스케일을 외우는 것보다 지금 지판의 어느 자리에 있는지 "
                        "아는 것이 목표입니다.")},
        {"02",
         QStringLiteral("밴드 연주에서 루트 음은 베이스가 담당합니다. 기타는 주로 3도와 7도를 "
                        "연주합니다. 이 두 음만 잡으면 코드가 바뀔 때 손가락 하나가 반음만 "
                        "움직입니다. 여기에 위로 두 음을 더 얹으면 드랍 2 보이싱이 됩니다. "
                        "빅밴드에서 멜로디 아래에 화음을 깔 때 쓰는 모양입니다.")},
        {"03",
         QStringLiteral("곡을 연주하다가 코드가 바뀌는 자리에서 손이 멈출 때가 있습니다. 4도 "
                        "진행은 손에 익어 있지만 2도나 3도로 가는 진행에서는 막히기 쉽습니다. "
                        "이 연습은 세 줄 위에서 트라이어드를 사이클로 이어 가면서 그 막힘을 "
                        "없앱니다. 버클리 기타과에서 매 학기 실기 시험으로 보던 과제입니다. "
                        "사이클, 줄, 전위 가운데 하루에 한 가지만 바꿉니다.")},
        {"04",
         QStringLiteral("2-5-1에서 컴핑하다가 솔로로 넘어갈 때, 코드를 잡고 있던 손 모양에서 "
                        "바로 라인이 나오면 체인지를 놓치지 않습니다. 웨스 몽고메리의 라인이 "
                        "그렇습니다. 그의 라인은 스케일이 아니라 코드 모양에서 나옵니다. "
                        "규칙은 하나입니다. 2와 5 사이에서는 라인을 바꾸지 않고, 1로 해결될 "
                        "때만 바꿉니다. 운지는 아직 채우지 않아 보류 상태입니다.")},
    };
    return texts;
}

// Mode lines, same shape.
const std::map<std::string, QString> &modeTexts()
{
    static const std::map<std::string, QString> texts{
        {"diagonal",
         QStringLiteral("오늘 연주할 키와 선법을 고릅니다. 루트를 6번줄에 두면 미파솔라로 "
                        "시작하고, 5번줄에 두면 시도레로 시작합니다. 두 폼을 합치면 지판 "
                        "전체가 됩니다. 선법을 바꿔도 운지는 같고 시작하는 음만 달라집니다. "
                        "그 소리 차이를 듣는 것이 목표입니다.")},
        {"diatonic-loop",
         QStringLiteral("한 키의 코드 일곱 개를 5도권으로 한 바퀴 돕니다. Autumn Leaves도 Fly Me to "
                        "the Moon도 이 한 바퀴 안에 있습니다. 연주하면서 지금 코드가 토닉인지 "
                        "넌토닉인지 소리 내어 말하면, 긴장이 풀리는 자리가 들리기 "
                        "시작합니다.")},
        {"secondary-dominant",
         QStringLiteral("스탠다드에는 키 밖의 세븐스 코드가 자주 나옵니다. C 키에서 Dm7 앞에 "
                        "Am7 대신 A7이 오는 진행이 대표적입니다. 이렇게 키 안의 코드를 "
                        "세븐스로 바꿔도 쉘에서는 3도 하나만 반음 올라갑니다. 새 운지를 외울 "
                        "필요 없이 손가락 하나만 옮기면 됩니다. 달라진 음은 지판에 테두리를 "
                        "그려 보여 줍니다.")},
        {"closed",
         QStringLiteral("이웃한 세 줄에 한 음씩 놓는 트라이어드입니다. 2·7 사이클은 세 음이 "
                        "함께 움직여 모양을 외우기에 좋습니다. 3·6과 4·5 사이클은 공통음을 "
                        "두고 나머지만 움직여 실제 곡 진행에 가깝습니다. 2·7이 손에 익은 "
                        "다음에 다른 사이클로 넘어갑니다.")},
        {"open",
         QStringLiteral("클로즈드에서 가운데 음을 한 옥타브 올린 보이싱입니다. 같은 세 "
                        "음이지만 줄 하나를 건너뛰어 간격이 벌어지므로 소리가 넓게 퍼집니다. "
                        "비워 둔 3번줄에 나중에 7도를 넣으면 그대로 드랍 2가 됩니다.")},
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
