import { t } from 'srf-viz/i18n';

/** 로봇에게 시키는 것: 명령 문장 또는 스킬 */
export type RecycleGoal = { text: string } | ({ skill: string } & Record<string, unknown>);
export type RecycleActionHost = {
  sendGoal(action: 'recycle/start', goal: RecycleGoal): Promise<SrfViz.Goal<{ state: 'done' | 'stopped' }>>;
  cancelGoal(action: 'recycle/stop'): Promise<{ success: boolean; message?: string }>;
} & SrfViz.Host;

/** 로봇의 액션 recycle (mission_manager): 미션 문장과 스킬이 같이 쓴다. 진행은 토픽 recycle/status · skills/status 로 온다 */
export class RecycleAction {
  private taken = 0;  // 받아들여진 목표의 수

  constructor(private readonly host: RecycleActionHost, private readonly tell: (text: SrfViz.Said, level: string) => void) {}

  /** 답: 받아들였나. 끝나면 label 과 함께 알린다 */
  async start(goal: RecycleGoal, label: string) {
    const { host } = this, asked = host.reference(), { accepted, error, result } = await host.sendGoal('recycle/start', goal), robot = asked || host.reference();  // 아직 ★ 이 없었으면 정해지기를 기다려 갔다
    const mine = accepted ? ++this.taken : 0;
    const end = (text: SrfViz.Said, level: string) => { if (accepted && host.reference() === robot) this.tell(t((tr) => `${label}: ${tr(text)}`), level); };  // 다른 로봇을 골랐으면 그 패널에 적지 않는다
    result.then(({ state }) => {
      if (state !== 'stopped') end('recycling-ws.mission.done', 'ok');
      else if (mine === this.taken) end('recycling-ws.recycle.stopped', 'warn');  // 새 목표에 밀려 멈춘 것은 그 목표의 글을 덮지 않는다
    }, (failure: Error) => { if (failure.name !== 'Disconnected') end(t((tr) => `${tr('recycling-ws.mission.failed')} — ${failure.message}`), 'bad'); });
    return { accepted, error };
  }

  /** 하던 미션과 스킬을 모두 */
  stop() { return this.host.cancelGoal('recycle/stop'); }
}
