// Orientation transforms ported from pc/studio.html.
const {width, height, pixels} = require('./matrix');
function inspectFrames(sequence) {
  let left = width, right = -1, top = height, bottom = -1;
  for (const frame of sequence) {
    for (let index = 0; index < pixels; index++) {
      if (frame[index] === 0) continue;
      const x = index % width;
      const y = Math.floor(index / width);
      left = Math.min(left, x);
      right = Math.max(right, x);
      top = Math.min(top, y);
      bottom = Math.max(bottom, y);
    }
  }
  if (right < left) return {left: 0, top: 0, cols: 0, rows: 0, symmetric: false};
  const symmetric = sequence.length > 1 && sequence.every(frame => {
    for (let y = top; y <= bottom; y++) {
      for (let x = left; x <= right; x++) {
        const value = frame[y * width + x];
        if (value !== frame[y * width + left + right - x] ||
            value !== frame[(top + bottom - y) * width + x]) return false;
      }
    }
    return true;
  });
  return {left, top, cols: right - left + 1, rows: bottom - top + 1, symmetric};
}

function rotatePreview(frame, rotation, layout) {
  const {left, top, cols, rows, symmetric} = layout;
  const direction = symmetric ? 0 : rotation;
  const sideways = direction % 180 !== 0;
  const fittedRows = sideways ? Math.min(rows, width) : rows;
  const destCols = sideways ? fittedRows : cols;
  const destRows = sideways ? cols : rows;
  const destLeft = Math.ceil((width - destCols) / 2);
  const destTop = Math.ceil((height - destRows) / 2);
  const result = new Uint8Array(pixels);
  for (let y = 0; y < destRows; y++) {
    for (let x = 0; x < destCols; x++) {
      let sx = x, sy = y;
      switch (direction) {
        case 90: sx = y; sy = fittedRows - 1 - x; break;
        case 180: sx = cols - 1 - x; sy = rows - 1 - y; break;
        case 270: sx = cols - 1 - y; sy = x; break;
      }
      const index = (top + sy) * width + left + sx;
      result[(destTop + y) * width + destLeft + x] = fittedRows === rows ? frame[index]
        : Math.round((frame[index] * (width - sy) + frame[index + width] * (sy + 1)) / height);
    }
  }
  return result;
}

module.exports = {inspectFrames, rotatePreview};
