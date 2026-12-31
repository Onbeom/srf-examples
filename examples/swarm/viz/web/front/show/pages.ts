import { t } from 'srf-viz/i18n';
import { H, W } from './size.ts';

export const showPage = () => `
  <div class="sw-page show-page">
    <div>
      <h4>${t('swarm.show.checklist')}</h4>
      <div class="sw-check"></div>
      <button type="button" class="go launch" style="width:100%;margin-top:7px">${t('swarm.show.launch')}</button>
    </div>
    <div style="display:flex;flex-direction:column;gap:6px">
      <h4>${t('swarm.draw.scenes')}</h4>
      <div class="sw-film strip"></div>
      <div class="sw-line"><span class="sw-dim">${t('swarm.draw.speed')}</span><input type="range" class="speed" min="0.5" max="3" step="0.1" value="2"><span class="sw-num tell"></span></div>
      <div class="sw-line"><label class="sw-line"><input type="checkbox" class="loop" checked><span>${t('swarm.draw.loop')}</span></label><span class="gap"></span>
        <button type="button" data-press="open-show">${t('swarm.draw.open')}</button><button type="button" data-press="save-show">${t('swarm.draw.save')}</button></div>
      <input type="file" class="show-file" accept=".json,application/json" style="display:none">
    </div>
  </div>`;
export const drawingPage = () => `
  <div class="sw-page drawing-page">
    <div class="sw-film sw-new">
      <h4>${t('swarm.draw.paper')}</h4>
      <canvas class="sw-paper" width="${W}" height="${H}"></canvas>
      <div class="sw-line"><input type="text" class="words" maxlength="12"><input type="color" class="color" value="#ff5bd1"></div>
      <div class="sw-line"><button type="button" data-press="choose-picture">${t('swarm.draw.file')}</button><button type="button" data-press="clear-paper">${t('swarm.draw.clear')}</button><label class="sw-line"><input type="checkbox" class="rub"><span>${t('swarm.draw.rub')}</span></label></div>
      <div class="sw-line"><span class="sw-dim">${t('swarm.draw.background')}</span><input type="range" class="background" min="5" max="200" value="60"><label class="sw-line"><input type="checkbox" class="outline" checked><span>${t('swarm.draw.outline')}</span></label></div>
      <h4 class="with-drones"></h4>
      <canvas class="sw-dots" width="${W}" height="${H}"></canvas>
      <div class="sw-line"><button type="button" class="go fly-now" data-press="fly-paper">${t('swarm.draw.now')}</button><button type="button" data-press="add-scene">${t('swarm.draw.add')}</button></div>
      <input type="file" class="picture-file" accept="image/*" style="display:none">
    </div>
  </div>`;
export const timeline = () => `
  <div class="sw-time">
    <div class="bar"><button type="button" class="play" data-press="play-ghost">${t('swarm.show.play_ghost')}</button><button type="button" class="halt" data-press="pause-show">${t('swarm.show.pause')}</button><span class="what sw-num"></span></div>
    <div class="lane"><canvas></canvas></div>
  </div>`;
