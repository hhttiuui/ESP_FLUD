const {bleFragments} = require('./protocol');
const SERVICE = 'fa577820-5b14-4971-92be-0d2027a30001';
const CHANNEL = 'fa577820-5b14-4971-92be-0d2027a30002';
const HOST = 'http://192.168.4.1';
const wait = ms => new Promise(resolve => setTimeout(resolve, ms));

function call(method, options = {}) {
  return new Promise((success, fail) => wx[method]({...options, success, fail}));
}

function message(error) {
  return error.message || error.errMsg || String(error);
}

function bleHelp() {
  const settings = wx.getSystemSetting ? wx.getSystemSetting() : {};
  const auth = wx.getAppAuthorizeSetting ? wx.getAppAuthorizeSetting() : {};
  if (settings.bluetoothEnabled === false) return '请先开启手机蓝牙。';
  if (auth.bluetoothAuthorized === 'denied') return '请在系统设置里允许微信使用蓝牙或附近设备。';
  if (settings.locationEnabled === false) return '请开启手机系统定位后重试。部分 Android 手机扫描 BLE 需要开启系统定位。';
  if (auth.locationAuthorized === 'denied') return '请在系统设置里允许微信使用位置，再搜索设备。';
  return '请确认板子运行正式 Studio 固件，关闭其他正在连接板子的蓝牙客户端。';
}

function matches(device) {
  return [device.name, device.localName].some(name => (name || '').trim().toUpperCase() === 'ESP-FLUID') ||
    (device.advertisServiceUUIDs || []).some(uuid => uuid.toLowerCase() === SERVICE);
}

async function awaitPacket(read, waitFor = wait) {
  for (let attempt = 0; attempt < 60; attempt++) {
    const state = await read();
    if (state === 2) return;
    if (state === 3) throw new Error('设备拒绝了数据包。若刚断开上传，等约 10 秒后重试。');
    if (state !== 1) throw new Error('设备上查不到该数据包');
    await waitFor(80);
  }
  throw new Error('等待设备确认超时');
}

function readBle(channel) {
  return new Promise((resolve, reject) => {
    function finish(error, value) {
      clearTimeout(timer);
      wx.offBLECharacteristicValueChange(listener);
      if (error) reject(error);
      else resolve(value);
    }
    function listener(event) {
      if (event.deviceId !== channel.deviceId || event.serviceId.toLowerCase() !== SERVICE ||
          event.characteristicId.toLowerCase() !== CHANNEL) return;
      if (event.value.byteLength !== 1) return finish(new Error('设备回执长度与 Studio 协议不符'));
      finish(null, new Uint8Array(event.value)[0]);
    }
    const timer = setTimeout(() => finish(new Error('等待蓝牙读取超时，请确认系统蓝牙配对提示')), 10000);
    wx.onBLECharacteristicValueChange(listener);
    call('readBLECharacteristicValue', channel).catch(error => finish(error));
  });
}

function bluetooth(onDisconnect) {
  let open = false;
  let deviceId = '';
  let channel = null;
  let disposed = false;
  const changed = event => {
    if (event.deviceId !== deviceId || event.connected) return;
    deviceId = '';
    channel = null;
    if (!disposed) onDisconnect();
  };

  async function init() {
    if (open) return;
    await call('openBluetoothAdapter');
    if (disposed) {
      await call('closeBluetoothAdapter').catch(() => {});
      throw new Error('工作台已关闭');
    }
    open = true;
    wx.onBLEConnectionStateChange(changed);
  }

  async function disconnect() {
    const id = deviceId;
    deviceId = '';
    channel = null;
    if (id) await call('closeBLEConnection', {deviceId: id}).catch(() => {});
  }

  return {
    async scan(update) {
      await init();
      const devices = new Map();
      const found = result => {
        for (const device of result.devices || []) {
          if (!matches(device) || !device.deviceId) continue;
          devices.set(device.deviceId, {
            deviceId: device.deviceId,
            name: device.localName || device.name || 'ESP-FLUID',
            signal: device.RSSI,
          });
        }
        if (!disposed) update(Array.from(devices.values()));
      };
      wx.onBluetoothDeviceFound(found);
      try {
        await call('startBluetoothDevicesDiscovery', {allowDuplicatesKey: true});
        await wait(6000);
        if (!disposed) found(await call('getBluetoothDevices'));
      } finally {
        wx.offBluetoothDeviceFound(found);
        await call('stopBluetoothDevicesDiscovery').catch(() => {});
      }
      return devices.size;
    },
    async connect(id) {
      await init();
      if (disposed) throw new Error('工作台已关闭');
      await call('stopBluetoothDevicesDiscovery').catch(() => {});
      await disconnect();
      deviceId = id;
      try {
        await call('createBLEConnection', {deviceId: id, timeout: 10000});
        if (disposed || deviceId !== id) {
          await call('closeBLEConnection', {deviceId: id}).catch(() => {});
          throw new Error('连接已断开');
        }
        const {services} = await call('getBLEDeviceServices', {deviceId: id});
        const service = services.find(item => item.uuid.toLowerCase() === SERVICE);
        if (!service) throw new Error('设备没有 Studio 服务，请检查所烧录的固件');
        const {characteristics} = await call('getBLEDeviceCharacteristics', {deviceId: id, serviceId: service.uuid});
        const characteristic = characteristics.find(item => item.uuid.toLowerCase() === CHANNEL);
        if (!characteristic || !characteristic.properties.write || !characteristic.properties.read) {
          throw new Error('Studio 特征值不可读写');
        }
        const selected = {deviceId: id, serviceId: service.uuid, characteristicId: characteristic.uuid};
        await readBle(selected);
        if (deviceId !== id) throw new Error('连接已断开');
        channel = selected;
      } catch (error) {
        await disconnect();
        throw error;
      }
    },
    disconnect,
    async write(packet) {
      const selected = channel;
      if (!selected) throw new Error('蓝牙未连接');
      for (const fragment of bleFragments(packet)) {
        if (channel !== selected) throw new Error('蓝牙已断开');
        await call('writeBLECharacteristicValue', {...selected, value: fragment.buffer, writeType: 'write'});
      }
      await awaitPacket(() => {
        if (channel !== selected) throw new Error('蓝牙已断开');
        return readBle(selected);
      });
    },
    async close() {
      disposed = true;
      if (!open) return;
      wx.offBLEConnectionStateChange(changed);
      await call('stopBluetoothDevicesDiscovery').catch(() => {});
      await disconnect();
      await call('closeBluetoothAdapter').catch(() => {});
    },
  };
}

async function wifiRequest(path, options = {}) {
  const response = await call('request', {url: HOST + path, timeout: 5000, ...options});
  if (response.statusCode === 409) throw new Error('设备正在处理其他数据包，请稍后重试');
  if (response.statusCode !== 200) throw new Error('设备 HTTP ' + response.statusCode);
  return response.data;
}

const wifi = {
  async connect() {
    const result = await wifiRequest('/api/link', {dataType: 'text'});
    if (typeof result !== 'string' || result.trim() !== 'ESP-FLUID') throw new Error('未发现正式 Studio 接口');
  },
  async write(packet) {
    const {id} = await wifiRequest('/api/packet', {
      method: 'POST', header: {'content-type': 'application/octet-stream'}, data: packet.buffer,
    });
    if (!Number.isInteger(id) || id <= 0) throw new Error('设备没有返回有效的请求编号');
    await awaitPacket(async () => (await wifiRequest('/api/packet?id=' + id)).status);
  },
};

module.exports = {call, wait, message, bleHelp, bluetooth, wifi};
