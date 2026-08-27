// 编程创建 Vela 模拟器虚拟设备（手环 192x490）
const path = require('path');
const os = require('os');
const { VvdManager } = require('@aiot-toolkit/emulator');

const manager = new VvdManager({
  vvdHome: path.join(os.homedir(), '.vela', 'vvd'),
  sdkHome: path.join(os.homedir(), '.vela', 'sdk'),
});

// 已存在的设备列表
console.log('当前设备:', manager.getVvdList().map(v => `${v.name} ${v.width}x${v.height}`));

const params = {
  name: 'Vela_Band9_192x490',
  arch: 'arm',
  width: '192',
  height: '490',
  imageType: 'vela-miwear-watch-5.0',
  density: '280',
};

const ok = manager.createVvd(params);
console.log('createVvd:', ok);
console.log('设备列表:', manager.getVvdList().map(v => `${v.name} ${v.width}x${v.height}`));
