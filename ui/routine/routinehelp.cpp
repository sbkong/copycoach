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
    // routine-spec.md 2.1 / 2.6 / 3.1 / 4.1 / 4.2 / 4.3 and routine-tips.md 2.2 / 2.3 / 3
    static const std::map<std::string, QString> texts{
        {"order",
         QStringLiteral("코드를 어떤 순서로 돌지 골라요. 5도권은 I, IV, vii, iii, vi, ii, V, I 순서로 "
                        "루트가 4도씩 올라가요. 스탠다드 진행은 대부분 이 순서예요. 스케일 "
                        "순서는 I, ii, iii 하고 한 음씩 올라가요.")},
        {"upper",
         QStringLiteral("쉘 위에 1번줄, 2번줄로 두 음을 더 얹어요. 다이어토닉 루프에서는 5도와 "
                        "9도, 세컨더리 도미넌트에서는 9도와 13도 쪽이에요. 루트를 숨기면 남는 "
                        "네 음이 3도 위 코드의 드랍 2가 돼요. Cmaj9에서 루트를 빼면 Em7이 되는 "
                        "식이죠. 세컨더리에서 다이어토닉은 키 안의 음으로 얹고, 크로매틱은 "
                        "마이너로 갈 때 b9와 b13으로 얹어요.")},
        {"drop2",
         QStringLiteral("루트 숨김이랑 어퍼 켬을 한 번에 켜요. 남는 네 음이 3도 위 코드의 드랍 "
                        "2예요. 지판 위 캡션에 그 코드 이름이 떠요. 루트나 어퍼를 따로 바꾸면 "
                        "이 스위치는 저절로 꺼져요.")},
        {"mode",
         QStringLiteral("대각선 폼을 어느 선법으로 칠지 골라요. 운지는 그대로고 시작하는 "
                        "음만 달라져요. 요일 루틴을 쓰면 오늘 선법은 자동으로 정해져요.")},
        {"root_on",
         QStringLiteral("폼의 루트를 5번줄에 둘지 6번줄에 둘지 골라요. 줄이 바뀌면 폼이 "
                        "통째로 바뀌어요.")},
        {"strings",
         QStringLiteral("트라이어드를 놓을 이웃한 세 줄이에요. 1이 가장 높은 줄이에요. 원본 "
                        "루틴은 1·2·3번줄만 썼는데 여기서는 네 세트 다 열어 뒀어요.")},
        {"inversion",
         QStringLiteral("맨 아래 음을 뭘로 할지예요. 기본은 루트, 1은 3도, 2는 5도가 맨 아래에 "
                        "와요. 자동은 C가 3~5프렛 근처에 오도록 키와 줄에 맞춰 골라 줘요. "
                        "개방현은 안 써요.")},
        {"cycle",
         QStringLiteral("다음 트라이어드로 몇 도씩 갈지예요. 2·7은 2도씩 가요. 세 음이 같이 "
                        "움직여서 모양 외우기에 좋아요. 3·6은 3도씩이고, 두 음은 그대로 두고 "
                        "한 음만 움직여요. 4·5는 4도씩이라 실제 곡 진행에 가장 가까워요. 낯선 "
                        "사이클에서 손이 멈추는데, 그걸 없애는 게 이 연습이에요.")},
        {"direction",
         QStringLiteral("사이클을 올라갈지 내려갈지예요. 위로는 2·6·4도씩, 아래로는 "
                        "7·3·5도씩 가요. 내려가기는 올라가기의 반대 순서예요.")},
    };
    return texts;
}

// Fretboard display segments and the key grid in the inspector (not mode options).
const std::map<std::string, QString> &displayTexts()
{
    static const std::map<std::string, QString> texts{
        {"label",
         QStringLiteral("점에 뭘 쓸지예요. 도수는 코드 안에서의 역할이고(R, 3, 7), 음이름은 실제 음이에요(C, E, B). "
                        "코드가 바뀌어도 같은 역할을 찾는 연습이면 도수, 지판의 음 자리를 외우는 중이면 음이름이 "
                        "편해요.")},
        {"color",
         QStringLiteral("점 색을 코드별로 칠할지 도수별로 칠할지예요. 코드별이면 코드 하나가 한 색이라 코드가 바뀌는 "
                        "게 보여요. 도수별이면 루트는 늘 같은 색이라 코드가 바뀌어도 역할이 보여요.")},
        {"root",
         QStringLiteral("루트를 보일지 숨길지예요. 숨김은 쉘만 남겨요. 베이스가 있는 밴드에서 내는 소리죠. 루트만은 "
                        "루트 자리만 남겨서 폼이 어디 있는지 볼 때 써요. 숨긴 음은 재생할 때도 안 울려요.")},
        {"keys",
         QStringLiteral("오늘 칠 키예요. 하나 누르면 지판과 타임라인이 그 키로 바뀌어요. 요일 루틴을 쓰면 오늘 키가 "
                        "미리 골라져 있어요.")},
    };
    return texts;
}

// Module lines: the playing situation first, then what the module gives (routine-tips.md section 7).
const std::map<std::string, QString> &moduleTexts()
{
    static const std::map<std::string, QString> texts{
        {"01",
         QStringLiteral("솔로 하다 보면 한 포지션에만 갇히죠. 프레이즈가 늘 같은 자리에서 "
                        "끊기고요. 대각선 스케일은 그 상자를 벗어나는 연습이에요. 3음, 4음 "
                        "그룹을 번갈아 밟으면서 지판을 비스듬히 건너갑니다. 목표는 스케일 "
                        "외우기가 아니에요. 지금 내가 지판 어디에 있는지 아는 거예요.")},
        {"02",
         QStringLiteral("밴드에서 컴핑할 때 루트는 베이스한테 맡기세요. 기타는 3도랑 7도만 "
                        "잡으면 돼요. 그러면 코드가 바뀔 때 손가락 하나씩 반음만 움직이면 "
                        "됩니다. 여기에 위로 두 음을 더 얹으면 드랍 2가 돼요. 빅밴드에서 "
                        "멜로디 밑에 화음을 깔 때 쓰는 보이싱이에요.")},
        {"03",
         QStringLiteral("곡 치다가 코드가 바뀌는 자리에서 손이 멈칫한 적 있죠. 4도로 가는 건 "
                        "손에 익어 있는데, 2도나 3도로 가면 거기서 막혀요. 세 줄 위에서 "
                        "트라이어드를 사이클로 이어 가면서 그 막힘을 없애는 연습이에요. "
                        "버클리 기타과에서 매 학기 실기로 보던 거예요. 사이클, 줄, 전위 중에 "
                        "오늘은 한 가지만 고르세요.")},
        {"04",
         QStringLiteral("2-5-1에서 컴핑하다가 솔로로 넘어갈 때, 코드 잡고 있던 손 모양에서 "
                        "바로 라인이 나오면 체인지를 안 놓쳐요. 웨스 몽고메리 라인이 그래요. "
                        "스케일이 아니라 코드 모양에서 나오거든요. 규칙은 하나예요. 2와 5 "
                        "사이에서는 라인을 바꾸지 말고 1로 풀릴 때만 바꾸세요. 운지는 아직 안 "
                        "채워서 보류예요.")},
    };
    return texts;
}

// Mode lines, same shape.
const std::map<std::string, QString> &modeTexts()
{
    static const std::map<std::string, QString> texts{
        {"diagonal",
         QStringLiteral("오늘 칠 키하고 선법을 고르세요. 루트를 6번줄에 두면 미파솔라로 "
                        "시작하고, 5번줄에 두면 시도레로 시작해요. 두 폼을 합치면 지판 전체가 "
                        "돼요. 선법을 바꿔도 운지는 그대로예요. 시작하는 음만 다르니까 소리 "
                        "차이를 들어 보세요.")},
        {"diatonic-loop",
         QStringLiteral("한 키의 코드 일곱 개를 5도권으로 한 바퀴 돌아요. Autumn Leaves도 Fly Me to "
                        "the Moon도 이 한 바퀴 안에 있어요. 치면서 토닉인지 넌토닉인지 소리 "
                        "내서 말해 보세요. 긴장이 풀리는 자리가 들리기 시작해요.")},
        {"secondary-dominant",
         QStringLiteral("스탠다드에는 키 밖의 세븐스 코드가 자주 끼어들어요. C 키에서 Dm7 앞에 "
                        "A7이 오는 식이죠. 그걸 쉘로 치면 손가락 하나만 반음 올리면 돼요. 바뀐 "
                        "음은 테두리로 표시해 줍니다. 새 운지를 외우는 게 아니라 한 손가락만 "
                        "옮기는 연습이에요.")},
        {"closed",
         QStringLiteral("이웃한 세 줄에 한 음씩 놓는 트라이어드예요. 2·7 사이클은 세 음이 "
                        "같이 움직여서 모양 외우기에 좋아요. 3·6이랑 4·5는 공통음을 두고 "
                        "나머지만 움직여서 실제 곡 진행에 가까워요. 2·7이 손에 붙기 전엔 다른 "
                        "사이클로 넘어가지 마세요.")},
        {"open",
         QStringLiteral("클로즈드에서 가운데 음을 한 옥타브 올린 거예요. 줄 하나를 "
                        "건너뛰니까 소리가 넓게 퍼져요. 같은 세 음인데 간격만 달라요. 비워 둔 "
                        "3번줄에 나중에 7도를 넣으면 그대로 드랍 2가 돼요.")},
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
    const QString option = lookup(optionTexts(), name);
    return option.isEmpty() ? lookup(displayTexts(), name) : option;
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
    QObject::connect(button, &QToolButton::clicked, button, [button, text] {
        QWhatsThis::showText(button->mapToGlobal(QPoint(0, button->height())), text, button);
    });
    return button;
}

} // namespace cc::ui
