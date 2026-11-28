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
         QStringLiteral("솔로 할 때 손이 한 포지션에 갇혀서 프레이즈가 거기서 끊기죠? 이 연습은 스케일을 대각선으로 "
                        "타고 지판을 가로질러 가는 거예요. 스케일을 외우는 게 아니라, 지금 내가 어디 있는지 "
                        "늘 아는 감각을 만드는 겁니다.")},
        {"diagonal",
         QStringLiteral("루트를 5번줄에 둘지 6번줄에 둘지, 어느 선법으로 칠지 고르면 폼이 바뀝니다. "
                        "12키 전부 열려 있어요.")},
        {"02",
         QStringLiteral("밴드에서 컴핑할 때 루트는 베이스가 쳐 주니까, 기타는 3도와 7도만 잡으면 됩니다. 그러면 코드가 "
                        "바뀌어도 손가락 두 개가 반음씩만 움직여요. 여기에 위로 두 음을 얹고 루트를 숨기면, "
                        "빅밴드 편곡에서 멜로디 아래를 채우는 드랍 2가 됩니다.")},
        {"diatonic-loop",
         QStringLiteral("한 키의 일곱 코드를 5도권이나 스케일 순서로 한 바퀴 돕니다. 치면서 \"토닉\", \"넌토닉\"을 "
                        "소리 내어 말해 보세요. 긴장이 풀리는 순간이 귀에 들어옵니다.")},
        {"secondary-dominant",
         QStringLiteral("5도권으로 돌다가, 다음 코드로 가는 길목을 V7로 바꿔 쳐 봅니다. 다이어토닉 쉘에서 한 음만 "
                        "반음 올리면 되고, 그 바뀐 음은 테두리로 보여 드려요.")},
        {"03",
         QStringLiteral("스탠다드를 치다 보면 다음 코드로 넘어갈 때 손이 멈칫하는 자리가 있죠. 세 줄 위에서 "
                        "트라이어드를 사이클로 이어 가며 그 멈칫함을 없애는 연습입니다. 사이클·줄·전위 중에 "
                        "오늘은 한 조합만 고르세요.")},
        {"closed",
         QStringLiteral("이웃한 세 줄에 한 음씩 놓는 클로즈드 트라이어드예요. 2·7은 세 음이 같이 움직이고, "
                        "3·6과 4·5는 공통음을 남겨 두고 나머지만 움직입니다.")},
        {"open",
         QStringLiteral("클로즈드의 가운데 음을 한 옥타브 올려서 줄 하나를 건너뛴 오픈 트라이어드. "
                        "같은 세 음인데 간격만 벌어져요.")},
        {"04",
         QStringLiteral("2-5-1에서 코드를 잡고 있던 바로 그 자리에서 솔로 라인을 뽑는 연습이에요(웨스 몽고메리 식). "
                        "규칙은 하나, 2와 5 사이에서는 라인을 바꾸지 말고 1로 해결할 때만 바꾸세요. "
                        "운지를 아직 채우지 않아 보류 중입니다.")},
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
