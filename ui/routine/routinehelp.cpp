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
         QStringLiteral("잼에서 솔로 코러스를 받았는데 아는 포지션 박스 안에서만 맴돌다 "
                        "프레이즈가 같은 자리에서 끊긴 적 있으시죠. 대각선 스케일은 한 "
                        "포지션에 머물지 않고 3음·4음 그룹을 번갈아 밟으며 지판을 가로지르는 "
                        "운지라, 낮은 포지션에서 시작한 라인을 끊지 않고 12프렛 너머까지 끌고 "
                        "갈 수 있습니다. 매일 10분, 오늘의 키와 선법 하나로 지판 전체를 한 번 "
                        "훑는 게 목표입니다.")},
        {"02",
         QStringLiteral("베이스가 있는 밴드에서 컴핑할 때 풀 코드를 다 잡으면 베이스와 "
                        "루트가 겹쳐 소리가 무겁고 코드 체인지마다 손이 바쁩니다. 쉘 "
                        "보이싱은 루트·3도·7도만 잡는 컴핑으로, 3도와 7도가 4번줄·3번줄에 "
                        "남아 2-5-1에서 손가락 하나씩 반음만 옮기면 체인지가 됩니다. 그 위에 "
                        "9도 같은 음을 두 개 얹고 루트를 베이스에게 넘기면 멜로디 아래를 "
                        "받치는 빅밴드 식 드랍 2 보이싱이 되고, 웨스가 코드 솔로에 쓰던 "
                        "모양이 바로 이것입니다.")},
        {"03",
         QStringLiteral("곡에서 코드가 바뀌는 자리마다 손이 멈칫하면 컴핑도 솔로도 흐름이 "
                        "끊깁니다. 4도 진행(All the Things You Are 같은 5도권 진행)은 손이 이미 "
                        "알지만 2도·3도로 움직이는 자리는 낯설어서 거기서 멈춥니다. 이 "
                        "모듈은 세 줄 위 트라이어드를 사이클로 이어 가며 그 멈칫거림을 "
                        "없애는 연습이고, 버클리 기타과가 매 학기 실기로 요구하던 것입니다. "
                        "사이클·줄세트·전위 중 오늘은 한 조합만 고르세요.")},
        {"04",
         QStringLiteral("2-5-1에서 컴핑하다 솔로로 넘어갈 때, 코드를 잡고 있던 손 모양에서 "
                        "바로 라인이 나오면 체인지를 놓치지 않습니다. 웨스 몽고메리 식 "
                        "라인은 스케일이 아니라 코드 모양에서 나오기 때문에 컴핑하던 "
                        "자리에서 솔로로 이어집니다. 규칙은 하나, 2와 5 사이에서는 라인을 "
                        "바꾸지 말고 1로 해결할 때만 바꾸세요. 운지는 아직 채워지지 않아 "
                        "보류입니다.")},
    };
    return texts;
}

// Mode lines, same shape.
const std::map<std::string, QString> &modeTexts()
{
    static const std::map<std::string, QString> texts{
        {"diagonal",
         QStringLiteral("오늘 연습할 키와 선법을 고릅니다. 루트를 6번줄에 두면 미·파·솔·라 "
                        "그룹으로, 5번줄에 두면 시·도·레 그룹으로 시작하는 폼이고, 둘을 "
                        "합치면 지판 전체를 덮습니다. 선법은 같은 운지를 다른 음에서 "
                        "시작하는 것뿐이라 손은 그대로고 소리만 달라지니, 그 차이를 듣는 게 "
                        "목표입니다.")},
        {"diatonic-loop",
         QStringLiteral("한 키의 다이어토닉 코드 일곱 개를 5도권 순서로 돕니다. Autumn Leaves, Fly "
                        "Me to the Moon 같은 스탠다드 진행이 전부 이 한 바퀴 안에 있어서, 이 "
                        "루프가 손에 붙으면 처음 보는 스탠다드도 쉘로 바로 따라갈 수 "
                        "있습니다. 치면서 토닉인지 넌토닉인지 소리 내어 말해 보세요. 긴장이 "
                        "풀리는 자리를 귀로 익히는 겁니다.")},
        {"secondary-dominant",
         QStringLiteral("스탠다드에는 키 밖의 도미넌트 7th가 자주 끼어듭니다(C 키의 A7 → "
                        "Dm7처럼). 다이어토닉 루프에서 다음 코드로 가는 자리를 V7로 바꿔 보면 "
                        "쉘에서 손가락 하나만 반음 옮기면 된다는 걸 손이 알게 되고, 바뀐 음은 "
                        "테두리로 표시됩니다. 곡에서 세컨더리 도미넌트를 만나도 새 운지가 "
                        "아니라 한 손가락 이동으로 처리하는 연습입니다.")},
        {"closed",
         QStringLiteral("이웃한 세 줄에 한 음씩 놓는 클로즈드 트라이어드입니다. 2·7 사이클은 "
                        "세 음이 같이 움직여 지판의 모양을 외우는 데 좋고, 3·6과 4·5는 "
                        "공통음을 남긴 채 나머지만 움직여 곡의 코드 진행에 가깝습니다. 2·7이 "
                        "손에 붙기 전에는 다른 사이클로 넘어가지 마세요.")},
        {"open",
         QStringLiteral("클로즈드의 가운데 음을 한 옥타브 올려 줄 하나를 건너뛴 오픈 "
                        "트라이어드입니다. 같은 세 음인데 간격이 벌어져 소리가 넓게 퍼지고, "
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
