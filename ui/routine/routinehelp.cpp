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
         QStringLiteral("코드가 도는 순서. 5도권 = I IV vii iii vi ii V I(루트가 4도씩 위로), "
                        "스케일 = I ii iii IV V vi vii I(2도씩). 스탠다드 대부분이 5도권 한 바퀴 안에 있다.")},
        {"upper",
         QStringLiteral("쉘(루트·3·7) 위 1·2번줄에 두 음을 더 얹는다(다이어토닉 루프는 5·9, 세컨더리는 9·13 계열). "
                        "루트를 숨기면 남는 네 음이 3도 위 코드의 드랍 2(Cmaj9 → Em7). "
                        "세컨더리 도미넌트: 다이어토닉 = 키 안의 음으로 9·13, 크로매틱 = 마이너 목표면 b9·b13.")},
        {"drop2",
         QStringLiteral("루트 숨김 + 어퍼 켬을 한 번에. 남는 네 음(3·7 + 어퍼 2음)이 3도 위 코드의 드랍 2 보이싱이다"
                        "(Cmaj9 → Em7, 캡션에 이름이 뜬다). 켜면 지판 표시의 루트가 숨김으로 바뀌고, "
                        "루트나 어퍼를 따로 바꾸면 저절로 꺼진다.")},
        {"mode",
         QStringLiteral("대각선 폼을 어느 선법으로 칠지. 1 이오니안 · 2 도리안 · 3 프리지안 · 4 리디안 · "
                        "5 믹솔리디안 · 6 에올리안 · 7 로크리안. 요일 루틴이 오늘 값을 정해 준다.")},
        {"root_on", QStringLiteral("폼의 루트를 어느 줄에 두는지. 5A = 5번줄, 6E = 6번줄. 폼이 통째로 바뀐다.")},
        {"strings",
         QStringLiteral("트라이어드를 놓는 인접 세 줄(1 = 가장 높은 줄). 원본은 123만 열었고 여기서는 넷 다.")},
        {"inversion",
         QStringLiteral("맨 아래 음으로 정하는 전위. 기본 = 루트, 1 = 3도, 2 = 5도. "
                        "자동 = 키·줄세트에 맞춰 C가 3~5프렛 근처에 오는 전위(개방현은 안 씀).")},
        {"cycle",
         QStringLiteral("다음 트라이어드로 가는 간격. 2·7 = 2도씩(세 음이 함께 이동, 모양 지도), "
                        "3·6 = 3도씩(두 음 공유, 한 음만 이동), 4·5 = 4도씩(한 음 공유, 곡 진행에 가깝다). "
                        "낯선 사이클이 손이 멈추는 자리다.")},
        {"direction", QStringLiteral("사이클을 올라갈지(↑ 2·6·4) 내려갈지(↓ 7·3·5). 내려가기는 역순이다.")},
    };
    return texts;
}

const std::map<std::string, QString> &lineTexts()
{
    static const std::map<std::string, QString> texts{
        {"01",
         QStringLiteral("솔로 차례가 왔는데 프레이즈가 포지션 상자 벽에서 끊길 때. 대각선 폼은 복도라 손이 "
                        "옆으로 기어가며 지판을 가로지른다. 목표는 스케일이 아니라 지금 어디에 있는지 아는 감각.")},
        {"diagonal", QStringLiteral("루트 줄(5A/6E)과 선법을 고르면 폼이 바뀐다. 키 12개 전부 열려 있다.")},
        {"02",
         QStringLiteral("베이스가 있는 밴드에서 컴핑할 때. 루트는 베이스 몫이라 기타는 3·7만 잡고, 코드가 바뀌면 "
                        "반음 두 개만 움직인다. 어퍼를 얹고 루트를 숨기면 빅밴드 편곡처럼 멜로디 아래로 짜는 드랍 2.")},
        {"diatonic-loop", QStringLiteral("5도권 또는 스케일 순서로 쉘 보이싱 8슬롯. 토닉/넌토닉을 말하며 친다.")},
        {"secondary-dominant",
         QStringLiteral("5도권 루프에서 다음 코드로 가는 자리를 V7로 바꿔 친다(목표가 다이어토닉이고 원래 V7 "
                        "자리가 아닐 때). 바뀐 음은 테두리로 표시.")},
        {"03",
         QStringLiteral("스탠다드 진행(All the Things You Are 같은 4도 사이클)에서 다음 코드로 갈 때 손이 멈추는 "
                        "자리를 없애는 연습. 세 줄 위 트라이어드는 코드 솔로와 멜로디 아래 받침의 재료다. "
                        "사이클 × 줄세트 × 전위 중 오늘 한 조합만.")},
        {"closed",
         QStringLiteral(
             "인접 세 줄에 한 음씩(클로즈드). 2·7은 평행 이동, 3·6과 4·5는 공통음을 두고 나머지만 움직인다.")},
        {"open", QStringLiteral("가운데 음을 옥타브 위로 올려 줄 하나를 건너뛴 오픈 트라이어드.")},
        {"04",
         QStringLiteral("2-5-1에서 코드를 치던 자리에서 바로 솔로 라인을 뽑을 때(웨스). 2와 5 사이에서는 라인을 "
                        "바꾸지 않고 해결(1)에서만 바꾼다. 운지를 채우기 전이라 보류.")},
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
    return lookup(optionTexts(), name);
}

QString moduleHelp(const std::string &moduleId)
{
    return lookup(lineTexts(), moduleId);
}

QString modeHelp(const std::string &modeId)
{
    return lookup(lineTexts(), modeId);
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
