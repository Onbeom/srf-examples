export interface Drone {
  p: number[];
  v: number;
  led: number[] | null;    // LED 에서 읽은 색 | null = 모른다
  asked: number[] | null;  // 시킨 색
  battery: number | null;  // 0 ~ 1
  voltage: number | null;
  dark: number;
  goal: number[] | null;
  home: number[] | null;
  leader: string;
  age: number;
  when: number;
  trail: (number[] & { when: number })[];
  error: number;
}
