import { t } from 'srf-viz/i18n';
import { BIN_HEIGHT, searchNo, searchPoints, zoneName, type Area, type Bin, type MapMarkers, type Marker, type Place, type Point, type Spot, type Zone } from './markers.ts';
import type { MissionHost, NewMarker, NewZone, Reply, Tell } from './MissionHost.ts';

const poseAt = ({ x, y }: Point, yaw = 0, z = 0) => ({ position: { x, y, z }, orientation: { x: 0, y: 0, z: Math.sin(yaw / 2), w: Math.cos(yaw / 2) } });
const middle = (a: Point, b: Point) => ({ x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 });

/** The markers and zones of the current map (map_marker node), and the changes to them */
export class MarkerBook {
  zones: Zone[] = [];
  markers: Marker[] = [];

  constructor(private readonly host: MissionHost, private readonly tell: Tell) {}

  take({ zones, markers }: MapMarkers) {
    this.zones = zones ?? [];
    this.markers = markers ?? [];
  }

  /** into markers.yaml of the map */
  async save() {
    const { ok } = await this.host.callService('markers/save', {}).catch(() => ({ ok: false }));
    this.tell(ok ? t('recycling-ws.mission.saved_markers_yaml_of_the_current_map') : t('recycling-ws.mission.save_failed_load_a_map_first'), ok ? 'ok' : 'bad');
  }

  private reply({ ok, error }: Reply, done: SrfViz.Said) { this.tell(ok ? done : t((tr) => `${tr('recycling-ws.mission.failed')}: ${error?.message || ''}`), ok ? 'ok' : 'bad'); }

  private async upsert(what: { markers?: NewMarker[]; zones?: NewZone[] }, done: SrfViz.Said) {
    this.reply(await this.host.callService('markers/upsert', what).catch((error: Error): Reply => ({ ok: false, error })), done);
  }

  saveBin(bin: Bin, a: Point, b: Point) {
    const name = zoneName(bin);
    return this.upsert({ zones: [{
      name, kind: 'bin', shape: 'box', pose: poseAt(middle(a, b), 0, BIN_HEIGHT / 2), size: { x: Math.abs(b.x - a.x), y: Math.abs(b.y - a.y), z: BIN_HEIGHT }, properties: { tag: String(bin.tag), category: bin.category },
    }] }, t((tr) => `${name} ${tr('recycling-ws.mission.set_press_save_to_map_to_keep_it')}`));
  }

  saveSpot(spot: Spot, place: Place) {
    const old = spot.find(this.markers), name = old?.name || spot.name;
    return this.upsert({ markers: [{ name, kind: old?.kind || spot.kind, pose: poseAt(place, place.yaw), scale: { x: 0, y: 0, z: 0 }, properties: { ...old?.properties, ...spot.properties } }] }, t((tr) => `${name} ${tr('recycling-ws.mission.set_press_save_to_map_to_keep_it')}`));
  }

  saveArea({ kind }: Area, a: Point, b: Point) {
    const used = new Set(this.zones.map((zone) => zone.name)), gate = kind === 'gate';
    let n = 1;
    while (used.has(`${kind}_${n}`)) ++n;
    const name = `${kind}_${n}`;
    return this.upsert({ zones: [{
      name, kind, shape: gate ? 'path' : 'box', pose: poseAt(middle(a, b)), size: gate ? { x: 0, y: 0, z: 0 } : { x: Math.abs(b.x - a.x), y: Math.abs(b.y - a.y), z: 0 },
      ...(gate ? { polygon: [{ x: a.x, y: a.y }, { x: b.x, y: b.y }] } : {}), properties: {},
    }] }, t((tr) => `${name} ${tr('recycling-ws.mission.set_press_save_to_map_to_keep_it')}`));
  }

  saveSearch(place: Place) {
    const n = Math.max(0, ...searchPoints(this.markers).map(searchNo)) + 1;
    return this.upsert({ markers: [{ name: `search_${n}`, kind: 'search', pose: poseAt(place, place.yaw), scale: { x: 0, y: 0, z: 0 }, properties: { role: 'search' } }] }, t((tr) => `${tr('recycling-ws.mission.search_point_2')} ${n}${tr('recycling-ws.mission.click_the_next_spot_press_save_to_map_to_keep_it')}`));
  }

  async remove(names: string[], label: SrfViz.Said) {
    this.reply(await this.host.callService('markers/remove', { names }).catch((): Reply => ({ ok: false })), t((tr) => `${tr(label)} ${tr('recycling-ws.mission.erased_press_save_to_map_to_keep_it')}`));
  }
}
