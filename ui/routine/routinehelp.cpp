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
    return lookup(optionTexts(), name);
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
