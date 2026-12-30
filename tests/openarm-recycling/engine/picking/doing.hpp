#pragma once
// 팔이 지금 하는 일. 서 있으면 그 까닭이다

namespace openarm_recycling {

enum class Doing {
  Goes,       // 물건 위로 가서 함께 간다
  Descends,
  Closes,
  Lifts,
  Carries,    // 통 위로
  LetsGo,     // 통 위에서 연다
  Returns,    // 기다리는 자리로
  Plans,      // 고르고 길을 찾는다
  Keeps,      // 정한 길이 떠날 때를 기다린다
  NoItem,     // 제 종류가 오지 않는다
  OtherArm,   // 다른 팔이 가운데에 있다
  TooWide,    // 제 종류는 있는데 모두 손보다 넓다
  NoWay       // 손에 들어오는 것이 있는데 닿지 않거나 때가 안 맞는다
};

}  // namespace openarm_recycling
