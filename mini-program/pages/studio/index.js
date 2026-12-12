const matrix = require('../../lib/matrix');
const {imagePresets, presets, animationFrames} = require('../../lib/presets');
const {inspectFrames, rotatePreview} = require('../../lib/orientation');
const protocol = require('../../lib/protocol');
const device = require('../../lib/device');

const tabs = [{id: 'image', label: '图片'}, {id: 'text', label: '文字'},
  {id: 'draw', label: '手绘'}, {id: 'animation', label: '动画'}];
const angles = [0, 90, 180, 270];

Page({
  data: {
    tabs, mode: 'image', ready: false,
    imageNames: imagePresets.map(item => item.name),
    animationNames: presets.map(item => item.name),
    imageIndex: 0, imageLabel: '山间日落', animationIndex: 0,
    fitNames: ['显示完整', '填满裁切', '拉伸'], fit: 0,
    angleNames: ['0°', '顺时针 90°', '180°', '逆时针 90°'],
    imageAngle: 0, previewAngle: 0,
    brightness: 100, contrast: 100, invert: false,
    text: '流体实验', fontSize: 11, scroll: true, textFps: 12, animationFps: 16,
    erasing: false, ink: 255, canUndo: false, mono: false, threshold: 128,
    paused: false, frameNumber: 0, frameCount: 0, rotationHint: '',
    slotNames: ['槽 0 · 15 KiB', '槽 1 · 7 KiB'], slot: 0,
    depthNames: ['4 bit 灰度', '8 bit 灰度'], depthIndex: 0, slotCapacity: 128,
    transport: 'ble', online: false, busy: false, scanning: false, devices: [],
    status: '连接设备后即可发送。', error: false, flashStatus: '', flashError: false,
  },

  onLoad() {
    this.drawing = matrix.empty();
    this.history = [];
    this.frames = [];
    this.frameIndex = 0;
    this.ble = device.bluetooth(() => {
      this.setData({online: false});
      this.showStatus('蓝牙已断开，请重新连接。', true);
    });
  },

  onReady() {
    this.createSelectorQuery().select('#matrix').fields({node: true, size: true})
      .select('#work').fields({node: true}).exec(results => {
        if (this.closed) return;
        const [panel, work] = results || [];
        if (!panel || !panel.node || !work || !work.node) {
          this.showStatus('点阵画布初始化失败，请更新手机微信后重试。', true);
          return;
        }
        this.panel = panel.node;
        const scale = Math.max(1, Math.min(3, wx.getWindowInfo().pixelRatio || 1));
        this.panel.width = Math.max(15, Math.round(panel.width * scale / 15) * 15);
        this.panel.height = this.panel.width * matrix.height / matrix.width;
        this.work = work.node;
        this.setData({ready: true});
        this.refresh();
      });
  },

  onShow() {
    this.hidden = false;
    if (this.panel) this.paint();
  },

  onHide() {
    this.hidden = true;
    clearTimeout(this.timer);
  },

  onUnload() {
    this.closed = true;
    clearTimeout(this.timer);
    this.ble.close();
  },

  showStatus(status, error = false) {
    if (!this.closed) this.setData({status, error});
  },

  refresh() {
    if (!this.work || this.closed) return;
    try {
      const {mode, text, fontSize, scroll, animationIndex, mono, threshold} = this.data;
      const frames = mode === 'image' ? [this.imageFrame()] :
        mode === 'text' ? matrix.rasterText(this.work, text.trim(), fontSize, scroll) :
        mode === 'draw' ? [this.drawing] : animationFrames(presets[animationIndex]);
      this.frames = frames.map(frame => matrix.output(frame, mono, threshold));
      this.frameIndex = 0;
      this.layout = inspectFrames(this.frames);
      this.setData({frameCount: this.frames.length, frameNumber: this.frames.length ? 1 : 0});
      this.paint();
    } catch (error) {
      this.frames = [];
      this.setData({frameCount: 0, frameNumber: 0});
      matrix.paint(this.panel, matrix.empty());
      this.showStatus('生成点阵失败。' + device.message(error), true);
    }
  },

  imageFrame() {
    const {imageIndex, imageAngle, fit, brightness, contrast, invert} = this.data;
    const angle = angles[imageAngle];
    let frame;
    if (this.image) {
      frame = matrix.rasterImage(this.work, this.image, {fit, angle});
    } else {
      frame = imagePresets[imageIndex].levels;
      if (angle) frame = rotatePreview(frame, angle, inspectFrames([frame]));
    }
    return matrix.adjust(frame, brightness, contrast, invert);
  },

  frameRate() {
    return this.data.mode === 'animation' ? this.data.animationFps : this.data.textFps;
  },

  paint() {
    if (!this.panel || this.closed || this.hidden) return;
    clearTimeout(this.timer);
    const direction = angles[this.data.previewAngle];
    const frame = this.frames[this.frameIndex];
    const drawing = this.data.mode === 'draw';
    const layout = this.layout;
    const rendered = frame && (!drawing || direction) ? rotatePreview(frame, direction, layout) : frame;
    matrix.paint(this.panel, rendered || matrix.empty());
    const hint = !frame || !direction ? '' : drawing ? '切回 0° 继续手绘' :
      layout.symmetric ? '对称动画保持原方向' :
        direction % 180 && layout.rows > matrix.width ? '旋转后居中，16 行压为 15 列' : '旋转后居中';
    this.setData({frameNumber: frame ? this.frameIndex + 1 : 0, rotationHint: hint});
    if (!this.data.paused && this.frames.length > 1) {
      this.timer = setTimeout(() => {
        this.frameIndex = (this.frameIndex + 1) % this.frames.length;
        this.paint();
      }, 1000 / this.frameRate());
    }
  },

  chooseMode(event) {
    const mode = event.currentTarget.dataset.mode;
    if (mode !== this.data.mode) this.setData({mode, paused: false, previewAngle: 0}, () => this.refresh());
  },

  setting(event) {
    const key = event.currentTarget.dataset.key;
    const fromPicker = event.currentTarget.dataset.picker;
    const value = fromPicker ? Number(event.detail.value) : event.detail.value;
    const changes = {[key]: value};
    if (key === 'animationIndex') changes.animationFps = presets[value].fps || 16;
    if (key === 'slot' || key === 'depthIndex') {
      changes.slotCapacity = protocol.capacity(changes.slot ?? this.data.slot,
        (changes.depthIndex ?? this.data.depthIndex) ? 8 : 4);
    }
    this.setData(changes, () => {
      if (['previewAngle', 'textFps', 'animationFps'].includes(key)) this.paint();
      if (['fit', 'imageAngle', 'brightness', 'contrast', 'invert', 'text', 'fontSize',
        'scroll', 'animationIndex', 'mono', 'threshold'].includes(key)) this.refresh();
    });
  },

  togglePlay() {
    this.setData({paused: !this.data.paused}, () => this.paint());
  },

  presetImage(event) {
    const index = Number(event.currentTarget.dataset.index);
    this.imageRequest = (this.imageRequest || 0) + 1;
    this.image = null;
    this.setData({imageIndex: index, imageLabel: imagePresets[index].name}, () => this.refresh());
  },

  async chooseImage() {
    if (!this.work) return;
    const request = this.imageRequest = (this.imageRequest || 0) + 1;
    try {
      const {tempFiles} = await device.call('chooseMedia', {
        count: 1, mediaType: ['image'], sourceType: ['album', 'camera'], sizeType: ['compressed'],
      });
      const path = tempFiles && tempFiles[0] && tempFiles[0].tempFilePath;
      if (!path) return;
      const image = this.work.createImage();
      await new Promise((resolve, reject) => {
        image.onload = resolve;
        image.onerror = () => reject(new Error('手机未能读取该图片'));
        image.src = path;
      });
      if (this.closed || request !== this.imageRequest) return;
      this.image = image;
      this.setData({imageLabel: '手机图片'}, () => this.refresh());
    } catch (error) {
      if (!/cancel/i.test(device.message(error))) this.showStatus('导入图片失败。' + device.message(error), true);
    }
  },

  remember() {
    this.history.push(this.drawing.slice());
    if (this.history.length > 24) this.history.shift();
    this.setData({canUndo: true});
  },

  drawTool(event) {
    this.setData({erasing: event.currentTarget.dataset.tool === 'eraser'});
  },

  undo() {
    if (!this.history.length) return;
    this.drawing = this.history.pop();
    this.setData({canUndo: this.history.length > 0});
    this.refresh();
  },

  clearDrawing() {
    if (!this.drawing.some(Boolean)) return;
    this.remember();
    this.drawing = matrix.empty();
    this.refresh();
  },

  imageToDrawing() {
    if (!this.work) return;
    try {
      const image = this.imageFrame();
      this.remember();
      this.drawing = image.slice();
      this.refresh();
    } catch (error) {
      this.showStatus('无法使用图片作底稿。' + device.message(error), true);
    }
  },

  touchStart(event) {
    if (this.data.mode !== 'draw' || this.data.previewAngle || !event.touches.length || !this.panel) return;
    const stroke = {start: event.touches[0], last: null};
    this.stroke = stroke;
    this.createSelectorQuery().select('#matrix').boundingClientRect(bounds => {
      if (!bounds || this.stroke !== stroke || this.closed) return;
      stroke.bounds = bounds;
      this.remember();
      this.drawTouch(stroke.start);
      if (stroke.next) this.drawTouch(stroke.next);
      if (stroke.ended) this.stroke = null;
    }).exec();
  },

  touchMove(event) {
    if (!this.stroke || !event.touches.length) return;
    if (this.stroke.bounds) this.drawTouch(event.touches[0]);
    else this.stroke.next = event.touches[0];
  },

  touchEnd() {
    if (!this.stroke) return;
    if (this.stroke.bounds) this.stroke = null;
    else this.stroke.ended = true;
  },

  drawTouch(touch) {
    const {bounds, last} = this.stroke;
    const px = Number.isFinite(touch.clientX) ? touch.clientX - bounds.left : touch.x;
    const py = Number.isFinite(touch.clientY) ? touch.clientY - bounds.top : touch.y;
    if (!Number.isFinite(px) || !Number.isFinite(py)) return;
    const x = Math.max(0, Math.min(matrix.width - 1, Math.floor(px * matrix.width / bounds.width)));
    const y = Math.max(0, Math.min(matrix.height - 1, Math.floor(py * matrix.height / bounds.height)));
    const from = last || {x, y};
    const steps = Math.max(1, Math.abs(x - from.x), Math.abs(y - from.y));
    const value = this.data.erasing ? 0 : this.data.ink;
    for (let i = 0; i <= steps; i++) {
      const col = Math.round(from.x + (x - from.x) * i / steps);
      const row = Math.round(from.y + (y - from.y) * i / steps);
      this.drawing[row * matrix.width + col] = value;
    }
    this.stroke.last = {x, y};
    this.refresh();
  },

  setTransport(event) {
    if (this.data.busy || this.data.online || this.data.scanning) return;
    this.setData({transport: event.currentTarget.dataset.transport, devices: []});
  },

  async scan() {
    if (this.data.busy || this.data.scanning) return;
    this.setData({scanning: true, devices: []});
    this.showStatus('正在搜索 ESP-FLUID…');
    try {
      const found = await this.ble.scan(devices => this.setData({devices}));
      if (found) this.showStatus('点选要连接的设备。');
      else this.showStatus('未找到 ESP-FLUID。' + device.bleHelp(), true);
    } catch (error) {
      this.showStatus(device.bleHelp() + ' ' + device.message(error), true);
    } finally {
      if (!this.closed) this.setData({scanning: false});
    }
  },

  async connect(event) {
    if (this.data.busy || this.data.online || this.data.scanning) return;
    const {transport} = this.data;
    const id = event.currentTarget.dataset.device;
    this.setData({busy: true});
    this.showStatus(transport === 'ble' ? '正在连接，若弹出蓝牙配对提示，请确认。' : '正在访问 ESP-FLUID 热点…');
    try {
      if (transport === 'ble') await this.ble.connect(id);
      else await device.wifi.connect();
      if (!this.closed) this.setData({online: true, devices: []});
      this.showStatus('设备已连接，可以发送画面。');
    } catch (error) {
      const hint = transport === 'wifi' ? '请先在手机设置里连上 ESP-FLUID 热点，并保持连接。' : '';
      this.showStatus('连接失败。' + hint + ' ' + device.message(error), true);
    } finally {
      if (!this.closed) this.setData({busy: false});
    }
  },

  async disconnect() {
    if (this.data.busy) return;
    this.setData({busy: true});
    await this.ble.disconnect();
    if (!this.closed) this.setData({busy: false, online: false});
    this.showStatus('设备连接已断开。');
  },

  async transmit(task, success, flash = false) {
    if (!this.data.online || this.data.busy) return;
    this.setData({busy: true});
    const link = this.data.transport === 'ble' ? this.ble : device.wifi;
    try {
      await task(async packet => {
        if (this.closed || !this.data.online) throw new Error('连接已断开');
        await link.write(packet);
      });
      this.showStatus(success);
      if (flash && !this.closed) this.setData({flashStatus: success, flashError: false});
    } catch (error) {
      const status = '发送失败。' + device.message(error);
      this.showStatus(status, true);
      if (flash && !this.closed) this.setData({flashStatus: status, flashError: true});
    } finally {
      if (!this.closed) this.setData({busy: false});
    }
  },

  sendCurrent() {
    const frame = this.frames[this.frameIndex];
    if (!frame) return;
    const packet = protocol.directPacket(frame, this.data.mono);
    this.showStatus('正在发送当前帧…');
    return this.transmit(write => write(packet), '板子已确认收到当前帧。');
  },

  async saveSlot() {
    if (!this.data.online || this.data.busy) return;
    const {slot, depthIndex} = this.data;
    let packets;
    try {
      packets = protocol.slotPackets(this.frames, slot, depthIndex ? 8 : 4, this.frameRate());
      const result = await device.call('showModal', {
        title: '写入动画槽 ' + slot,
        content: '将用这 ' + packets.data.length + ' 帧覆盖该槽里的内容。',
        confirmText: '写入',
      });
      if (!result.confirm) return;
    } catch (error) {
      this.showStatus(device.message(error), true);
      return;
    }
    return this.transmit(async write => {
      this.setData({flashStatus: '正在准备 Flash 槽 ' + slot + '…', flashError: false});
      await write(packets.begin);
      await device.wait(150);
      for (const [index, packet] of packets.data.entries()) {
        await write(packet);
        if (!this.closed) this.setData({flashStatus: '正在写入槽 ' + slot + ' · ' + (index + 1) + ' / ' + packets.data.length + ' 帧'});
        await device.wait(45);
      }
      await write(packets.end);
    }, '槽 ' + slot + ' 已保存，设备已确认校验。', true);
  },

  async exportPng() {
    if (!this.panel || !this.frames.length) return;
    try {
      const {tempFilePath} = await new Promise((success, fail) =>
        wx.canvasToTempFilePath({canvas: this.panel, fileType: 'png', success, fail}, this));
      await device.call('previewImage', {current: tempFilePath, urls: [tempFilePath]});
    } catch (error) {
      this.showStatus('导出 PNG 失败。' + device.message(error), true);
    }
  },

  copyHex() {
    const frame = this.frames[this.frameIndex];
    if (!frame) return;
    const packet = protocol.directPacket(frame, this.data.mono);
    const data = Array.from(packet, value => value.toString(16).padStart(2, '0')).join(' ');
    device.call('setClipboardData', {data}).catch(error =>
      this.showStatus('复制 HEX 失败。' + device.message(error), true));
  },
});
