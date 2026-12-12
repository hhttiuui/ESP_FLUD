const {width, height, pixels} = require('./matrix');
const SLOT_BYTES = [15 * 1024, 7 * 1024];

function directPacket(frame, mono) {
  const payload = mono ? new Uint8Array(height * 2) : frame;
  if (mono) {
    frame.forEach((value, i) => {
      const x = i % width;
      if (value) payload[Math.floor(i / width) * 2 + (x >> 3)] |= 0x80 >> (x & 7);
    });
  }
  const packet = new Uint8Array(6 + payload.length);
  packet.set([0xa5, 1, mono ? 1 : 0, height, width, payload.length]);
  packet.set(payload, 6);
  return packet;
}

function capacity(slot, depth) {
  return Math.floor(SLOT_BYTES[slot] / (depth === 8 ? pixels : pixels / 2));
}

function crc16(crc, bytes) {
  for (const byte of bytes) {
    crc ^= byte << 8;
    for (let bit = 0; bit < 8; bit++) crc = ((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0)) & 0xffff;
  }
  return crc;
}

function slotPackets(frames, slot, depth, fps) {
  const count = frames.length;
  if (!count || count > capacity(slot, depth)) throw new Error('帧数超出所选槽位容量');
  const rate = Math.round(fps * 10);
  const full = depth === 8;
  const begin = Uint8Array.of(0xa5, 5, slot, count & 255, count >> 8, 4, full ? 0 : 1, rate & 255, rate >> 8, 255);
  let crc = 0xffff;
  const data = frames.map((frame, index) => {
    const payload = full ? frame : Uint8Array.from({length: pixels / 2}, (_, i) =>
      (frame[i * 2] & 0xf0) | (frame[i * 2 + 1] >> 4));
    const packet = new Uint8Array(6 + payload.length);
    packet.set([0xa5, 6, index & 255, index >> 8, 0, payload.length]);
    packet.set(payload, 6);
    crc = crc16(crc, payload);
    return packet;
  });
  return {begin, data, end: Uint8Array.of(0xa5, 7, 0, 0, 0, 2, crc & 255, crc >> 8)};
}

function bleFragments(packet) {
  const result = [Uint8Array.of(1)];
  for (let offset = 0; offset < packet.length; offset += 19) {
    const chunk = packet.subarray(offset, offset + 19);
    const fragment = new Uint8Array(chunk.length + 1);
    fragment[0] = 2;
    fragment.set(chunk, 1);
    result.push(fragment);
  }
  result.push(Uint8Array.of(3));
  return result;
}

module.exports = {directPacket, capacity, crc16, slotPackets, bleFragments};
