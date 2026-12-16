// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/routinehelp.h"

#include "ui/theme/icons.h"

#include <QToolButton>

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
         QStringLiteral("코드 진행 순서입니다. 5도권은 루트가 4도씩 올라갑니다(Cmaj7 → Fmaj7 → Bm7b5 → Em7 → Am7 → "
                        "Dm7 → G7). 스케일은 루트가 2도씩 올라갑니다(Cmaj7 → Dm7 → Em7).")},
        {"upper",
         QStringLiteral("쉘(3도·7도) 위에 1번줄·2번줄로 두 음을 더 잡습니다. 다이어토닉 루프는 5도·9도, 세컨더리 "
                        "도미넌트는 9도·13도입니다(크로매틱은 마이너로 갈 때 b9·b13). 루트를 숨기면 남는 네 음이 3도 "
                        "위 코드의 드롭 2 보이싱입니다(Cmaj9 → Em7).")},
        {"drop2",
         QStringLiteral("루트 숨김과 어퍼 켬을 한 번에 켭니다. 지판에 남는 네 음이 3도 위 코드의 드롭 2 보이싱이고, 그 "
                        "코드 이름이 지판에 나옵니다(Cmaj9 → Em7). 루트나 어퍼를 따로 바꾸면 꺼집니다.")},
        {"mode",
         QStringLiteral("대각선 폼의 선법입니다. 선법이 바뀌어도 운지는 같고 시작음만 다릅니다(C 이오니안과 D 도리안은 "
                        "같은 폼). 요일 루틴이 오늘 선법 두 개를 정합니다.")},
        {"root_on",
         QStringLiteral("폼의 루트를 잡는 줄입니다. 6번줄 루트는 미파솔라, 5번줄 루트는 시도레로 시작합니다. 운지는 "
                        "시도레 1·2·4, 미파솔라 1·2·3·3입니다.")},
    };
    return texts;
}

// Module 03 options (routine-spec.md 3.1, routine-tips.md 3).
const std::map<std::string, QString> &triadOptionTexts()
{
    static const std::map<std::string, QString> texts{
        {"strings",
         QStringLiteral("트라이어드를 잡는 인접한 세 줄입니다. 1번줄이 가장 높은 줄입니다. 원문 루틴은 1·2·3번줄만 "
                        "썼고, 여기서는 네 줄세트 모두 됩니다.")},
        {"inversion",
         QStringLiteral("맨 아래 음입니다. 기본은 루트, 1은 3도, 2는 5도입니다. 자동은 C가 3~5프렛에 오는 자리바꿈을 "
                        "키와 줄세트에 맞춰 고릅니다. 개방현은 쓰지 않습니다.")},
        {"cycle",
         QStringLiteral("다음 트라이어드로 가는 음정입니다. 2·7은 세 음이 모두 움직여서 모양 익히기에 맞습니다. 3·6은 "
                        "두 음이 남고 한 음만 움직입니다. 4·5는 한 음이 남고 두 음이 움직이고, 스탠다드 진행과 가장 "
                        "가깝습니다. 2·7이 익숙해진 뒤에 다른 사이클로 갑니다.")},
        {"direction",
         QStringLiteral("사이클의 방향입니다. 상행은 루트가 2·6·4도 올라갑니다(2·7 사이클이면 C → Dm). 하행은 같은 "
                        "길을 거꾸로 갑니다(C → B°).")},
    };
    return texts;
}

// Module 05 options (docs/features/rudiment.md sections 5 and 15; the inside / outside and roll definitions are its
// section 12 and 15 sources).
const std::map<std::string, QString> &rudimentOptionTexts()
{
    static const std::map<std::string, QString> texts{
        {"pair",
         QStringLiteral("연습할 두 줄입니다. 6번 줄이 가장 낮은 줄입니다(5·4는 5번 줄과 4번 줄). 6·4처럼 한 줄을 "
                        "건너뛴 쌍은 피크가 가운데 줄을 넘어갑니다.")},
        {"notes",
         QStringLiteral("낮은 줄에서 치는 음의 개수입니다. 두 줄의 개수가 모두 홀수이면 줄을 넘는 방식이 한 가지만 "
                        "나옵니다. 그 밖에는 두 방식이 섞입니다.")},
        {"span",
         QStringLiteral("연습할 줄의 범위입니다. 6~4는 6번 줄부터 4번 줄까지 세 줄, 6~1은 여섯 줄 전부입니다. 줄이 "
                        "많을수록 한 바퀴가 길어집니다.")},
        {"per",
         QStringLiteral("줄 하나에서 치는 음의 개수입니다. 1음은 음마다 줄을 넘습니다. 차례로 올라갈 때 짝수이면 "
                        "줄을 넘는 방식이 한 가지이고, 홀수이면 두 방식이 번갈아 나옵니다.")},
        {"skip",
         QStringLiteral("줄을 치는 순서입니다. 끔은 낮은 줄부터 차례로 칩니다. 켬은 두 줄 위로 갔다가 한 줄 아래로 "
                        "돌아옵니다(여섯 줄이면 6, 4, 5, 3, 4, 2, 3, 1번 줄). 피크가 줄 하나를 넘어갑니다.")},
        {"notes_high",
         QStringLiteral("높은 줄에서 치는 음의 개수입니다. 같게는 낮은 줄과 같은 개수입니다. 다르게 두면 한 줄에 "
                        "오래 머물다가 넘어갑니다(낮은 줄 3음, 높은 줄 1음).")},
        {"way",
         QStringLiteral("두 줄을 치는 순서입니다. 상행은 낮은 줄에서 높은 줄로 갑니다. 하행은 같은 음을 거꾸로 "
                        "칩니다. 왕복은 올라갔다가 내려옵니다. 하행은 줄을 넘는 방식이 상행과 반대입니다.")},
        {"start",
         QStringLiteral("첫 음의 피킹 방향입니다. 두 줄의 음이 모두 홀수인 상행에서 다운으로 시작하면 아웃사이드(낮은 "
                        "줄 다운, 높은 줄 업), 업으로 시작하면 인사이드(낮은 줄 업, 높은 줄 다운)입니다. "
                        "아웃사이드는 피크가 두 줄 바깥을 돌고, 인사이드는 두 줄 사이를 지납니다.")},
        {"set", QStringLiteral("롤을 치는 인접한 세 줄입니다. 1번 줄이 가장 높은 줄입니다(234는 4·3·2번 줄).")},
        {"roll",
         QStringLiteral("세 줄을 치는 순서입니다. 포워드는 낮은 줄, 가운데 줄, 높은 줄 순서입니다. 백워드는 낮은 "
                        "줄에서 높은 줄로 건너뛴 다음 가운데 줄을 칩니다.")},
        {"hold",
         QStringLiteral("같은 음을 반복하는 줄입니다. 낮은 줄이면 낮은 음을 반복하고 높은 줄의 음이 바뀝니다. 높은 "
                        "줄이면 그 반대입니다.")},
        {"moves",
         QStringLiteral("페달 음 사이에 치는 음의 개수입니다. 다른 줄에서 낮은 음부터 차례로 칩니다(페달, 1, 페달, "
                        "2).")},
    };
    return texts;
}

// Fretboard display segments and the key grid in the inspector (not mode options).
const std::map<std::string, QString> &displayTexts()
{
    static const std::map<std::string, QString> texts{
        {"label",
         QStringLiteral("점에 적는 글자입니다. 도수는 코드 안의 역할(R, 3, 7), 음이름은 실제 음(C, E, B)입니다. 코드 "
                        "안의 역할을 익힐 때는 도수, 지판 위치를 외울 때는 음이름이 맞습니다.")},
        {"color",
         QStringLiteral(
             "점 색의 기준입니다. 기능별은 코드의 기능이 한 색입니다. 구성음에 키의 4도가 없는 코드(1 · 3 · 6도)는 "
             "토닉, 있는 코드(2 · 4 · 5 · 7도)는 논토닉입니다. 세컨더리 도미넌트는 따로 한 색입니다. 토닉 코드에서는 "
             "키의 4도가, 논토닉 코드에서는 키의 1도가 어보이드입니다(1도가 코드톤인 2 · 4도 코드는 제외). 도수별은 "
             "루트가 늘 같은 색이라 역할이 보입니다.")},
        {"feel",
         QStringLiteral("8분음표 두 개를 치는 느낌입니다. 스트레이트는 두 음의 길이가 같습니다. 스윙은 앞 음이 길고 뒤 "
                        "음이 짧습니다. 쪽을 고르면 그 쪽에 정해진 느낌이 선택됩니다. 한 쪽 안에서 느낌이 바뀌는 "
                        "패턴에는 악보에 Swing feel이 적혀 있습니다. 직접 고르면 쪽 전체가 그 느낌입니다. "
                        "셋잇단음표와 16분음표는 그대로이고, 6/8처럼 8분음표가 한 박인 박자에는 스윙이 없습니다.")},
        {"root",
         QStringLiteral("루트 표시입니다. 숨김은 쉘(3도·7도)만 남깁니다. 밴드에서 베이스가 루트를 칠 때의 기타 "
                        "보이싱입니다. 루트만은 폼 위치 확인용입니다. 숨긴 음은 재생에서도 빠집니다.")},
        {"keys",
         QStringLiteral("오늘 연습할 키입니다. 누르면 지판과 악보가 그 키로 바뀝니다. 요일 루틴이 오늘 키 두 개를 "
                        "정합니다. 하루 두 키씩 6일이면 12키 한 바퀴입니다.")},
        {"memo", QStringLiteral("연습 중 막히는 구간과 연습 방법을 기록합니다. 예: Fmaj7 3도 손가락 늦음, ♩ 60 → 66.")},
    };
    return texts;
}

/// The window's head and example per topic (user 2026-12-07; mockup routine-help.html). The example runs the
/// module in the current key; the slot numbers follow the generators (02 in fourths: Cmaj7 Fmaj7 Bm7b5 Em7 Am7
/// Dm7 G7, so slots 5-6 are the Dm7 → G7 of the text; 03 closed 2-7 up: C Dm Em).
struct TopicHead {
    const char *crumb;
    const char *title;
    std::optional<HelpExample> example;
    std::vector<std::string> related;
};

const std::map<std::string, TopicHead> &topicHeads()
{
    using Options = std::map<std::string, std::string>;
    const Options scale{{"root_on", "5A"}, {"mode", "1"}};
    const Options loop{{"order", "circle5"}, {"upper", "off"}};
    const Options loopUpper{{"order", "circle5"}, {"upper", "on"}};
    const Options closed{{"strings", "123"}, {"inversion", "auto"}, {"cycle", "2-7"}, {"direction", "up"}};
    static const std::map<std::string, TopicHead> heads{
        {"01",
         {"스케일",
          "스케일: 지판을 가로질러",
          HelpExample{"01", "diagonal", scale},
          {"diagonal", "vertical", "horizontal", "root_on"}}},
        {"diagonal",
         {"스케일 › 운지 패턴",
          "대각선 폼: 3음·4음 묶음",
          HelpExample{"01", "diagonal", scale},
          {"vertical", "horizontal", "root_on", "mode"}}},
        {"vertical",
         {"스케일 › 운지 패턴",
          "수직 폼: 한 포지션 네 칸",
          HelpExample{"01", "vertical", scale},
          {"diagonal", "horizontal", "root_on"}}},
        {"horizontal",
         {"스케일 › 운지 패턴",
          "수평 폼: 한 줄",
          HelpExample{"01", "horizontal", scale},
          {"diagonal", "vertical", "root_on"}}},
        {"mode",
         {"스케일 › 연습 설정",
          "선법: 같은 폼, 다른 시작음",
          HelpExample{"01", "diagonal", {{"root_on", "5A"}, {"mode", "2"}}},
          {"diagonal", "keys"}}},
        {"root_on",
         {"스케일 › 연습 설정",
          "루트 위치: 5번 줄과 6번 줄",
          HelpExample{"01", "diagonal", {{"root_on", "6E"}, {"mode", "1"}}},
          {"diagonal"}}},
        {"02",
         {"쉘 + 드롭 2",
          "쉘 보이싱: 3도와 7도만",
          HelpExample{"02", "diatonic-loop", loop, 5, 2},
          {"diatonic-loop", "secondary-dominant", "upper", "drop2"}}},
        {"diatonic-loop",
         {"쉘 + 드롭 2 › 모드",
          "다이어토닉 루프: 5도권 한 바퀴",
          HelpExample{"02", "diatonic-loop", loop, 0, 3},
          {"order", "secondary-dominant"}}},
        {"secondary-dominant",
         {"쉘 + 드롭 2 › 모드",
          "세컨더리 도미넌트: 키 밖의 7th",
          HelpExample{"02", "secondary-dominant", {{"upper", "off"}}, 0, 2},
          {"upper", "diatonic-loop"}}},
        {"order",
         {"쉘 + 드롭 2 › 단계",
          "순서: 5도권과 스케일",
          HelpExample{"02", "diatonic-loop", {{"order", "scale"}, {"upper", "off"}}, 0, 3},
          {"diatonic-loop"}}},
        {"upper",
         {"쉘 + 드롭 2 › 단계",
          "어퍼 스트럭처: 쉘 위의 두 음",
          HelpExample{"02", "diatonic-loop", loopUpper, 0, 2},
          {"drop2"}}},
        {"drop2",
         {"쉘 + 드롭 2 › 단계",
          "드롭 2: 루트 없는 네 음",
          HelpExample{"02", "diatonic-loop", loopUpper, 0, 2, true},
          {"upper", "root"}}},
        {"03",
         {"트라이어드",
          "트라이어드: 세 줄 위의 사이클",
          HelpExample{"03", "closed", closed, 0, 3},
          {"closed", "open", "cycle"}}},
        {"closed",
         {"트라이어드 › 모드",
          "클로즈드: 인접한 세 줄",
          HelpExample{"03", "closed", closed, 0, 3},
          {"open", "strings", "inversion"}}},
        {"open",
         {"트라이어드 › 모드",
          "오픈: 가운데 음을 한 옥타브 위로",
          HelpExample{"03", "open", {{"cycle", "2-7"}, {"direction", "up"}}, 0, 3},
          {"closed", "cycle"}}},
        {"strings",
         {"트라이어드 › 단계",
          "줄: 세 줄 한 세트",
          HelpExample{"03",
                      "closed",
                      {{"strings", "234"}, {"inversion", "auto"}, {"cycle", "2-7"}, {"direction", "up"}},
                      0,
                      3},
          {"inversion"}}},
        {"inversion",
         {"트라이어드 › 단계",
          "전위: 맨 아래 음",
          HelpExample{"03",
                      "closed",
                      {{"strings", "123"}, {"inversion", "1st"}, {"cycle", "2-7"}, {"direction", "up"}},
                      0,
                      3},
          {"strings"}}},
        {"cycle",
         {"트라이어드 › 단계",
          "사이클: 다음 코드로 가는 음정",
          HelpExample{"03",
                      "closed",
                      {{"strings", "123"}, {"inversion", "auto"}, {"cycle", "3-6"}, {"direction", "up"}},
                      0,
                      3},
          {"direction"}}},
        {"direction",
         {"트라이어드 › 단계",
          "방향: 상행과 하행",
          HelpExample{"03",
                      "closed",
                      {{"strings", "123"}, {"inversion", "auto"}, {"cycle", "2-7"}, {"direction", "down"}},
                      0,
                      3},
          {"cycle"}}},
        {"label", {"보기", "라벨: 도수와 음이름", std::nullopt, {"color"}}},
        {"color", {"보기", "색: 기능별과 도수별", std::nullopt, {"label"}}},
        {"root", {"보기", "루트 강조", std::nullopt, {"drop2"}}},
        {"keys", {"연습할 키", "연습할 키", std::nullopt, {"mode"}}},
        {"memo", {"연습 일지", "메모", std::nullopt, {}}},
    };
    return heads;
}

// Module 05's topics (docs/features/rudiment.md), apart so topicHeads stays a readable size.
const std::map<std::string, TopicHead> &rudimentTopicHeads()
{
    using Options = std::map<std::string, std::string>;
    const Options picking{{"pair", "54"}, {"notes", "1"}, {"start", "down"}};
    const Options rolling{{"set", "234"}, {"roll", "forward"}, {"start", "down"}};
    const Options pedal{{"pair", "54"}, {"hold", "low"}, {"moves", "3"}, {"start", "down"}};
    static const std::map<std::string, TopicHead> heads{
        {"06", {"릭", "릭: 등록한 프레이즈를 12키로", std::nullopt, {"lick", "keys"}}},
        {"07", {"리듬", "리듬: 패턴을 읽고 치기", std::nullopt, {"one-note", "scale", "chord-tone", "feel"}}},
        {"one-note", {"리듬 › 모드", "한 음: 리듬만", std::nullopt, {"07", "scale"}}},
        {"scale", {"리듬 › 모드", "스케일: 리듬에 스케일을", std::nullopt, {"07", "chord-tone"}}},
        {"chord-tone", {"리듬 › 모드", "코드톤: 리듬에 코드를", std::nullopt, {"07", "scale"}}},
        {"feel", {"리듬 › 단계", "느낌: 스트레이트와 스윙", std::nullopt, {"07"}}},
        {"lick", {"릭 › 등록", "등록: 파일에서 릭으로", std::nullopt, {"06"}}},
        {"05",
         {"루디먼트",
          "루디먼트: 줄 넘기 피킹",
          HelpExample{"05", "two-string", picking},
          {"two-string", "multi-string", "three-string", "pedal-tone"}}},
        {"multi-string",
         {"루디먼트 › 모드",
          "여러 줄: 세 줄에서 여섯 줄까지",
          HelpExample{"05", "multi-string", {{"span", "61"}, {"per", "2"}, {"skip", "off"}, {"start", "down"}}},
          {"span", "per", "skip", "way", "start"}}},
        {"two-string",
         {"루디먼트 › 모드",
          "두 줄: 낮은 줄에서 높은 줄로",
          HelpExample{"05", "two-string", picking},
          {"pair", "notes", "way", "start"}}},
        {"three-string",
         {"루디먼트 › 모드", "세 줄 롤: 세 줄에 한 음씩", HelpExample{"05", "three-string", rolling}, {"set", "roll"}}},
        {"pedal-tone",
         {"루디먼트 › 모드", "페달: 한 음을 반복", HelpExample{"05", "pedal-tone", pedal}, {"hold", "moves"}}},
    };
    return heads;
}

// Module 05's option topics, apart for the same reason: the two-string mode's ...
const std::map<std::string, TopicHead> &rudimentOptionHeads()
{
    static const std::map<std::string, TopicHead> heads{
        {"span",
         {"루디먼트 › 단계",
          "줄: 세 줄에서 여섯 줄",
          HelpExample{"05", "multi-string", {{"span", "63"}, {"per", "1"}, {"start", "down"}}},
          {"per", "skip"}}},
        {"per",
         {"루디먼트 › 단계",
          "줄당 음: 한 줄에 몇 음",
          HelpExample{"05", "multi-string", {{"span", "64"}, {"per", "3"}, {"start", "down"}}},
          {"span", "start"}}},
        {"skip",
         {"루디먼트 › 단계",
          "줄 건너뛰기: 두 줄 위로, 한 줄 아래로",
          HelpExample{"05", "multi-string", {{"span", "61"}, {"per", "1"}, {"skip", "on"}, {"start", "down"}}},
          {"span", "per"}}},
        {"pair",
         {"루디먼트 › 단계",
          "줄: 두 줄 한 쌍",
          HelpExample{"05", "two-string", {{"pair", "64"}, {"notes", "1"}, {"start", "down"}}},
          {"notes"}}},
        {"notes",
         {"루디먼트 › 단계",
          "낮은 줄 음: 홀수와 짝수",
          HelpExample{"05", "two-string", {{"pair", "54"}, {"notes", "3"}, {"start", "down"}}},
          {"notes_high", "start"}}},
        {"notes_high",
         {"루디먼트 › 단계",
          "높은 줄 음: 같게와 다르게",
          HelpExample{"05", "two-string", {{"pair", "54"}, {"notes", "3"}, {"notes_high", "1"}, {"start", "down"}}},
          {"notes"}}},
        {"way",
         {"루디먼트 › 단계",
          "방향: 상행, 하행, 왕복",
          HelpExample{"05", "two-string", {{"pair", "54"}, {"notes", "2"}, {"way", "both"}, {"start", "down"}}},
          {"start"}}},
        {"start",
         {"루디먼트 › 단계",
          "시작: 다운과 업",
          HelpExample{"05", "two-string", {{"pair", "54"}, {"notes", "1"}, {"start", "up"}}},
          {"notes", "way"}}},
    };
    return heads;
}

// ... and the roll's and the pedal's.
const std::map<std::string, TopicHead> &rudimentShapeHeads()
{
    using Options = std::map<std::string, std::string>;
    const Options rolling{{"set", "234"}, {"roll", "forward"}, {"start", "down"}};
    const Options pedal{{"pair", "54"}, {"hold", "low"}, {"moves", "3"}, {"start", "down"}};
    static const std::map<std::string, TopicHead> heads{
        {"set", {"루디먼트 › 단계", "줄: 세 줄 한 세트", HelpExample{"05", "three-string", rolling}, {"roll"}}},
        {"roll",
         {"루디먼트 › 단계",
          "롤: 포워드와 백워드",
          HelpExample{"05", "three-string", {{"set", "234"}, {"roll", "backward"}, {"start", "down"}}},
          {"set"}}},
        {"hold",
         {"루디먼트 › 단계",
          "페달 줄: 낮은 줄과 높은 줄",
          HelpExample{"05", "pedal-tone", {{"pair", "54"}, {"hold", "high"}, {"moves", "2"}, {"start", "down"}}},
          {"moves"}}},
        {"moves", {"루디먼트 › 단계", "움직이는 음: 페달 사이의 음", HelpExample{"05", "pedal-tone", pedal}, {"hold"}}},
    };
    return heads;
}

/// The head of a topic id in any of the tables, or null.
const TopicHead *topicHead(const std::string &id)
{
    for (const auto *heads : {&topicHeads(), &rudimentTopicHeads(), &rudimentOptionHeads(), &rudimentShapeHeads()}) {
        if (const auto it = heads->find(id); it != heads->end()) {
            return &it->second;
        }
    }
    return nullptr;
}

// Module lines: what goes wrong without it, then what the module is (routine-tips.md section 7).
const std::map<std::string, QString> &moduleTexts()
{
    static const std::map<std::string, QString> texts{
        {"01",
         QStringLiteral("한 포지션 안에서만 치면 프레이즈가 포지션 끝에서 끊깁니다. 대각선 스케일은 3음 그룹(시도레)과 "
                        "4음 그룹(미파솔라)을 줄마다 번갈아 잡으면서 지판을 가로지릅니다. 스케일 암기가 아니라 지금 "
                        "지판 어디에 있는지 아는 연습입니다.")},
        {"02",
         QStringLiteral("밴드에서는 베이스가 루트를 치므로 기타는 3도와 7도(가이드톤)만 잡습니다. 코드가 바뀔 때 "
                        "손가락 하나가 반음만 움직입니다(Dm7 → G7은 C → B). 위에 두 음을 더 잡으면 드롭 2 "
                        "보이싱입니다.")},
        {"03",
         QStringLiteral("4도 진행은 손에 익어 있지만 2도·3도 진행에서는 코드가 바뀔 때 막힙니다. 세 줄 위에서 "
                        "트라이어드를 사이클로 이어서 막히는 구간을 없앱니다. 버클리 기타과 매 학기 실기 과제입니다. "
                        "사이클·줄세트·자리바꿈 중 하루에 하나만 바꿉니다.")},
        {"05",
         QStringLiteral("얼터네이트 피킹에서 가장 어려운 것은 줄을 넘는 순간입니다. 루디먼트는 두 줄을 번갈아 치면서 "
                        "줄 넘는 동작만 반복합니다. 다운과 업은 줄이 바뀌어도 건너뛰지 않고 번갈아 칩니다.")},
        {"06",
         QStringLiteral("릭을 한 키로만 외우면 다른 키의 곡에서 쓰지 못합니다. 등록한 릭을 연습할 키로 옮겨서 칩니다. "
                        "운지 모양은 그대로 두고 프렛만 옮깁니다.")},
        {"07",
         QStringLiteral(
             "리듬을 악보에서 읽고 바로 치는 연습입니다. 등록한 리듬 패턴을 한 음, 스케일, 코드톤으로 칩니다. "
             "한 패턴은 보통 네 마디입니다.")},
    }; // 04 라인 text lives in routine-tips.md section 7 until the module returns (TODO.md)
    return texts;
}

// Mode lines, same shape.
const std::map<std::string, QString> &modeTexts()
{
    static const std::map<std::string, QString> texts{
        {"diagonal",
         QStringLiteral("루트를 6번줄에 잡으면 미파솔라, 5번줄에 잡으면 시도레로 시작합니다. 두 폼을 합치면 지판 "
                        "전체입니다. 선법이 바뀌어도 운지는 같고 시작음만 다릅니다.")},
        {"vertical",
         QStringLiteral("루트 프렛 한 칸 아래부터 네 칸 안에서 여섯 줄을 다 칩니다(손가락 하나에 프렛 하나). 포지션을 "
                        "옮기지 않고 한 키의 음을 전부 보는 연습입니다.")},
        {"horizontal",
         QStringLiteral("루트 줄 한 줄에서 0프렛부터 22프렛까지 스케일 음만 칩니다. 줄 하나 위에서 온음·반음 간격을 "
                        "눈과 손에 익힙니다.")},
        {"diatonic-loop",
         QStringLiteral("한 키의 다이어토닉 코드 일곱 개를 5도권으로 한 바퀴 돕니다. 스탠다드 진행 대부분이 이 안에 "
                        "있습니다(Autumn Leaves, Fly Me to the Moon). 코드마다 토닉인지 넌토닉인지 소리 내어 말하면서 "
                        "칩니다.")},
        {"secondary-dominant",
         QStringLiteral("스탠다드에는 키 밖의 7th 코드가 자주 나옵니다(C 키에서 Dm7 앞의 A7). 다이어토닉 코드를 7th로 "
                        "바꾸면 쉘에서는 3도 한 음만 반음 올라갑니다(Am7의 C → A7의 C#). 바뀐 음은 지판에 테두리로 "
                        "표시합니다.")},
        {"closed",
         QStringLiteral(
             "인접한 세 줄에 한 음씩 잡는 트라이어드입니다. 2·7 사이클은 세 음이 모두 움직여서 모양 익히기에 "
             "맞습니다. 3·6과 4·5는 공통음을 두고 나머지만 움직여서 스탠다드 진행에 가깝습니다.")},
        {"two-string",
         QStringLiteral("두 줄에서 낮은 줄을 먼저 치고 높은 줄로 넘어갑니다. 음은 연습할 키의 메이저 스케일이고 한 "
                        "포지션 안에 있습니다. 한 음은 8분음표입니다.")},
        {"one-note",
         QStringLiteral("리듬만 칩니다. 음은 연습할 키의 으뜸음 하나입니다. 박을 세면서 음의 길이와 쉼표에 "
                        "집중합니다.")},
        {"scale",
         QStringLiteral("같은 리듬을 연습할 키의 메이저 스케일로 칩니다. 으뜸음에서 한 음씩 올라가고 포지션 끝에서 "
                        "돌아 내려옵니다.")},
        {"chord-tone",
         QStringLiteral("같은 리듬을 1도 코드의 구성음(1 · 3 · 5 · 7)으로 칩니다. 낮은 음부터 올라가고 끝에서 돌아 "
                        "내려옵니다.")},
        {"lick",
         QStringLiteral("Guitar Pro(.gp)나 MusicXML 파일을 등록하면 앱이 복사해 두고 다시 읽습니다. 쉼표 마디로 나뉜 "
                        "프레이즈는 릭 하나씩으로 들어옵니다. 키는 조표나 음에서 정하고, 다르면 고칩니다.")},
        {"multi-string",
         QStringLiteral("세 줄에서 여섯 줄까지를 얼터네이트 피킹으로 지나갑니다. 줄마다 같은 개수의 음을 치고 다음 "
                        "줄로 넘어갑니다. 음은 연습할 키의 메이저 스케일이고 한 포지션 안에 있습니다.")},
        {"three-string",
         QStringLiteral("세 줄에 한 음씩 잡고 얼터네이트 피킹으로 돌립니다. 블루그래스의 크로스피킹입니다. 음은 "
                        "연습할 키의 1도 트라이어드입니다. 세 음이라 한 바퀴마다 다운과 업이 바뀝니다.")},
        {"pedal-tone",
         QStringLiteral("한 줄의 음 하나를 반복하고 그 사이에 다른 줄의 음을 하나씩 칩니다. 음 하나마다 줄을 "
                        "넘습니다.")},
        {"open",
         QStringLiteral("클로즈드 보이싱의 가운데 음을 한 옥타브 올린 보이싱입니다. 줄 하나를 건너뛰어서 소리가 넓게 "
                        "퍼집니다. 비워 둔 줄에 7도를 넣으면 드롭 2입니다.")},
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
    for (const auto *texts : {&optionTexts(), &triadOptionTexts(), &rudimentOptionTexts(), &displayTexts()}) {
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

std::optional<HelpTopic> helpTopic(const std::string &id)
{
    const TopicHead *head = topicHead(id);
    if (head == nullptr) {
        return std::nullopt;
    }
    HelpTopic topic;
    topic.id = id;
    topic.crumb = QString::fromUtf8(head->crumb);
    topic.title = QString::fromUtf8(head->title);
    for (const QString &text : {moduleHelp(id), modeHelp(id), optionHelp(id)}) {
        if (!text.isEmpty()) {
            topic.paragraphs.push_back(text);
        }
    }
    if (!moduleHelp(id).isEmpty() && head->example) { // a module topic: its example mode's line too
        topic.paragraphs.push_back(modeHelp(head->example->modeId));
    }
    topic.example = head->example;
    topic.related = head->related;
    return topic;
}

QToolButton *
helpButton(const QString &subject, const std::string &topic, const Theme &theme, QWidget *parent, HelpOpener open)
{
    auto *button = new QToolButton(parent);
    button->setIcon(Icons(theme).icon(QStringLiteral("circle-question-mark")));
    button->setAutoRaise(true);
    button->setToolTip(QStringLiteral("설명"));
    button->setAccessibleName(QStringLiteral("%1 도움말").arg(subject));
    setHelpTopic(button, topic);
    QObject::connect(button, &QToolButton::clicked, button, [button, open = std::move(open)] {
        open(button->property("helpTopic").toString().toStdString());
    });
    return button;
}

void setHelpTopic(QToolButton *button, const std::string &topic)
{
    button->setProperty("helpTopic", QString::fromStdString(topic));
    const auto found = helpTopic(topic);
    button->setProperty("helpText", found && !found->paragraphs.isEmpty() ? found->paragraphs.first() : QString());
}

QString firstSentence(const QString &text)
{
    static const QString stop = QStringLiteral("다.");
    const qsizetype at = text.indexOf(stop);
    return at < 0 ? text : text.left(at + stop.size());
}

} // namespace cc::ui
