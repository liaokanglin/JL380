# -*- coding: utf-8 -*-
"""
bin_viewer.py — 在 PC 浏览器里预览 nanping.bin 矢量地图

用法:
    python bin_viewer.py [bin文件] [端口]
    然后浏览器打开 http://127.0.0.1:8000

不依赖任何 CDN / 外部库, 断网也能用。
bin 里没有的瓦片会画成红色虚线框, 方便确认设备上的“白块”是不是缺瓦片。
bin 带 label 节时, 地名/路名/水名会以彩色文字盖在瓦片上 (和设备端一致)。
左下角 B / T 按钮对应设备上的 B / T 按键:
    B: 简化图层 (白色 = 完整图层, 灰色 = 只留海/水体/铁路/道路)
    T: 文字标注 (白色 = 显示, 灰色 = 隐藏)
鼠标拖动平移, 滚轮缩放; 也可以在右下角输入“纬度,经度”回车跳转。
"""

import json
import math
import os
import re
import struct
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

BIN_PATH = sys.argv[1] if len(sys.argv) > 1 else "nanping.bin"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 8000

# 地图底色。瓦片 SVG 不再自带整块底色矩形（见 osm_to_bin.py 的 BASE_FILL 和
# map_tiles.c 的 MAP_BASE_FILL_COLOR），由预览页面铺一层底色代替。
BASE_FILL = "#f1eee6"

HEADER_FORMAT = "<8sIIIIIIQQ"
INDEX_FORMAT = "<B3xIIQI"
LABEL_SECTION_HEADER_FORMAT = "<II"
LABEL_TILE_FORMAT = "<B3xIIII"
LABEL_RECORD_FORMAT = "<IIBBxx"

LABEL_KIND_NAMES = {
    0: "place", 1: "road_major", 2: "water",
    3: "green", 4: "poi", 5: "road_minor",
    6: "building",
}

INDEX = {}   # (zoom, x, y) -> (offset, size)
LABELS = {}  # (zoom, x, y) -> [(world_x, world_y, kind, text)]
META = {}
VIEW = {}


def tile_center_latlon(z, tx, ty):
    """XYZ 瓦片坐标（可带小数）转经纬度, 取瓦片中心。"""

    n = (1 << z) * 256.0
    wx = (tx + 0.5) * 256.0
    wy = (ty + 0.5) * 256.0

    lat = math.degrees(math.atan(math.sinh(math.pi * (1.0 - 2.0 * wy / n))))
    lon = wx / n * 360.0 - 180.0

    return lat, lon


def load_bin():
    with open(BIN_PATH, "rb") as f:
        magic, ver, tile_size, minz, maxz, count, label_off, idx_off, _ = \
            struct.unpack(HEADER_FORMAT, f.read(48))

        if magic != b"JLMAP001":
            raise SystemExit("不是 JLMAP001 格式: " + str(magic))

        f.seek(idx_off)
        for _ in range(count):
            zoom, x, y, off, size = struct.unpack(INDEX_FORMAT, f.read(24))
            INDEX[(zoom, x, y)] = (off, size)

        if label_off:
            load_labels(f, label_off)

    META.update(
        version=ver, tile_size=tile_size,
        min_zoom=minz, max_zoom=maxz, tile_count=count,
        label_tiles=len(LABELS)
    )

    # 用中间缩放的瓦片范围定位数据, 一打开就停在地图上方, 不会是一片空白
    z = min(maxz, 14)
    cells = [(x, y) for (zz, x, y) in INDEX if zz == z]

    if not cells:
        z = minz
        cells = [(x, y) for (zz, x, y) in INDEX if zz == z]

    xs = [c[0] for c in cells]
    ys = [c[1] for c in cells]
    lat, lon = tile_center_latlon(
        z, (min(xs) + max(xs)) / 2.0, (min(ys) + max(ys)) / 2.0
    )

    VIEW.update(zoom=z, lat=lat, lon=lon)

    # 抽一张瓦片确认 bin 是否带简化模式区间 (旧转换器生成的没有,
    # 这时 B 按钮等于没按, 会把完整图层画出来)
    first = next((k for k in INDEX if k[0] == z), None) or \
        next(iter(INDEX), None)
    if first is not None:
        data = read_tile(*first)
        end = data.find(b">") if data else -1
        has_simple = bool(end >= 0 and SIMPLE_RANGE_RE.search(data[:end]))
        META["simple"] = has_simple
        if has_simple:
            print("简化模式区间: 有")
        else:
            print("简化模式区间: 无 —— bin 是旧转换器生成的, "
                  "B 按钮无效, 请重新运行 osm_to_bin.py")

    print("已加载:", BIN_PATH)
    st = os.stat(BIN_PATH)
    print("文件: %d 字节, 修改时间 %s"
          % (st.st_size, time.strftime("%m-%d %H:%M:%S",
                                       time.localtime(st.st_mtime))))
    print("缩放级别: %d - %d, 瓦片总数: %d" % (minz, maxz, count))
    print("数据中心: %.5f, %.5f (z%d)" % (lat, lon, z))
    print("预览地址: http://127.0.0.1:%d/#%d/%.5f/%.5f"
          % (PORT, z, lat, lon))


def load_labels(f, section_off):
    """读取 bin 末尾的标注节: 节头 -> 瓦片索引 -> 每张瓦片的文本记录。"""

    f.seek(section_off)
    entry_count, data_rel = struct.unpack(LABEL_SECTION_HEADER_FORMAT,
                                          f.read(8))
    data_base = section_off + data_rel

    entries = []
    for _ in range(entry_count):
        z, x, y, off, size = struct.unpack(
            LABEL_TILE_FORMAT, f.read(struct.calcsize(LABEL_TILE_FORMAT)))
        entries.append((z, x, y, off, size))

    total = 0
    for z, x, y, off, size in entries:
        f.seek(data_base + off)
        buf = f.read(size)
        pos = 0
        recs = []

        while pos + 12 <= len(buf):
            wx, wy, kind, tlen = struct.unpack_from(LABEL_RECORD_FORMAT,
                                                    buf, pos)
            pos += 12
            if pos + tlen > len(buf):
                break
            text = buf[pos:pos + tlen].decode("utf-8", "replace")
            pos += tlen
            recs.append((wx, wy, kind, text))

        LABELS[(z, x, y)] = recs
        total += len(recs)

    print("文字标注: %d 条 / %d 张瓦片" % (total, len(LABELS)))


def read_tile(zoom, x, y):
    key = (zoom, x, y)
    if key not in INDEX:
        return None
    off, size = INDEX[key]
    with open(BIN_PATH, "rb") as f:
        f.seek(off)
        return f.read(size)


# 根元素上的 mk<i>-off="..." mk<i>-len="..." 属性对 (osm_to_bin.py 写入)
SIMPLE_RANGE_RE = re.compile(
    rb'mk(\d+)-off="(\d+)"\s+mk(\d+)-len="(\d+)"'
)


def read_simple_tile(zoom, x, y):
    """和设备端驱动一样: 只取简化模式保留图层的字节区间, 拼成一份完整 SVG。

    bin 是旧转换器生成的 (没有 mk 属性) 时退回完整瓦片, 和设备端行为一致。
    """

    data = read_tile(zoom, x, y)
    if data is None:
        return None

    root_end = data.find(b">")
    if root_end < 0:
        return data

    ranges = []
    for m in SIMPLE_RANGE_RE.finditer(data[:root_end]):
        if m.group(1) != m.group(3):
            continue
        off, length = int(m.group(2)), int(m.group(4))
        if length > 0 and off + length <= len(data):
            ranges.append((off, length))

    if not ranges:
        return data

    ranges.sort()
    return b"".join(data[off:off + length] for off, length in ranges)


HTML = """<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<title>nanping.bin 预览</title>
<style>
  html, body { margin: 0; height: 100%; background: #1f2124; overflow: hidden;
               font: 13px/1.4 system-ui, "Microsoft YaHei", sans-serif; }
  #view { position: absolute; inset: 0; cursor: grab; touch-action: none;
          overflow: hidden; background: __BASEFILL__; }
  #view.dragging { cursor: grabbing; }
  .tile { position: absolute; width: 256px; height: 256px;
          user-select: none; -webkit-user-drag: none; }
  .missing { position: absolute; width: 256px; height: 256px;
             box-sizing: border-box; border: 2px dashed #ff5252;
             background: rgba(255, 82, 82, .07); }
  .missing span { position: absolute; left: 6px; top: 4px;
                  color: #ff8a80; font-size: 11px; white-space: nowrap; }
  #labels { position: absolute; inset: 0; overflow: hidden;
            pointer-events: none; }
  .lbl { position: absolute; white-space: nowrap;
         transform: translate(-50%, -50%); color: #333; font-size: 12px;
         text-shadow: 0 0 2px #fff, 0 0 2px #fff, 0 0 3px #fff; }
  .lbl.k0 { font-size: 14px; font-weight: 600; color: #1b1b1b; }
  .lbl.k2 { color: #1a5c9e; }
  .lbl.k3 { font-size: 11px; color: #2c6b2c; }
  .lbl.k4 { font-size: 11px; color: #7a5a1e; }
  .lbl.k5 { font-size: 11px; color: #555; }
  #hud { position: absolute; left: 8px; bottom: 8px; padding: 6px 9px;
         background: rgba(0, 0, 0, .68); color: #eee; border-radius: 6px;
         display: flex; gap: 12px; align-items: center; }
  #hud b { color: #8ab4f8; font-weight: 600; }
  #hud .warn { color: #ff8a80; }
  #hud input { width: 168px; padding: 2px 5px; border-radius: 4px;
               border: 1px solid #555; background: #2b2d30; color: #eee; }
  #hud button { padding: 2px 9px; border-radius: 4px; border: 1px solid #555;
                background: #2b2d30; color: #fff; font: inherit; cursor: pointer; }
  /* 白色 = 功能开启/完整图层 (和设备端同一套颜色约定), 灰色 = 简化/隐藏 */
  #hud button.off { color: #777; border-color: #3a3d41; }
  #hud .tip { color: #9aa0a6; }
</style>
</head>
<body>
<div id="view"></div>
<div id="hud">
  <b id="zoominfo">z</b>
  <span id="posinfo"></span>
  <button id="btn-simple" title="B: 简化图层 (只留海/水体/铁路/道路)">B</button>
  <button id="btn-labels" title="T: 文字标注开关">T</button>
  <span class="tip">拖动平移 · 滚轮缩放</span>
  <span class="warn">红框 = bin 里缺瓦片</span>
  <input id="goto" placeholder="纬度,经度 回车跳转">
</div>
<script>
const MINZ = __MINZ__, MAXZ = __MAXZ__;
const DEF_ZOOM = __ZOOM__, DEF_LAT = __LAT__, DEF_LON = __LON__;
const HAS_LABELS = __HASLABELS__;

const view = document.getElementById('view');
const hudZ = document.getElementById('zoominfo');
const hudPos = document.getElementById('posinfo');
const goto = document.getElementById('goto');

/* B / T 按钮, 对应设备上的 B / T 按键 */
const btnSimple = document.getElementById('btn-simple');
const btnLabels = document.getElementById('btn-labels');

/* 和手表端默认状态一致: B 按下 = 简化图层, T 开启 = 显示标注 */
let simple = true;
let labelsOn = true;

function updateButtons() {
  /* 白色 = 完整图层 / 标注显示中, 灰色 = 简化 / 隐藏 */
  btnSimple.classList.toggle('off', simple);
  btnLabels.classList.toggle('off', !labelsOn);
}

btnSimple.addEventListener('click', () => {
  simple = !simple;
  updateButtons();
  schedule();
});

btnLabels.addEventListener('click', () => {
  labelsOn = !labelsOn;
  updateButtons();
  schedule();
});

/* 标注层: 瓦片是 <img>, 标注用绝对定位的 <span> 盖在上面 */
const labelLayer = document.createElement('div');
labelLayer.id = 'labels';

/* 'z/x/y' -> [{x, y, k, t}]; null 表示正在请求, 避免重复发 */
const LABEL_CACHE = new Map();

let zoom = DEF_ZOOM;
let center = { lat: DEF_LAT, lon: DEF_LON };
let pending = false;

function worldX(lon, z) { return (lon + 180) / 360 * 256 * Math.pow(2, z); }

function worldY(lat, z) {
  const r = lat * Math.PI / 180;
  return (1 - Math.log(Math.tan(r) + 1 / Math.cos(r)) / Math.PI) / 2 *
         256 * Math.pow(2, z);
}

function latOf(wy, z) {
  const n = 256 * Math.pow(2, z);
  return Math.atan(Math.sinh(Math.PI * (1 - 2 * wy / n))) * 180 / Math.PI;
}

function lonOf(wx, z) { return wx / (256 * Math.pow(2, z)) * 360 - 180; }

function clampZoom(z) { return Math.max(MINZ, Math.min(MAXZ, z)); }

function clampLat(lat) { return Math.max(-85.05, Math.min(85.05, lat)); }

/* 标注是归一化世界坐标 (0..1 映射到 32 位), 与瓦片边界无关 */
function renderLabels(z, ox, oy, tx0, tx1, ty0, ty1, n, W, H) {
  const frag = document.createDocumentFragment();
  const scale = 256 * Math.pow(2, z) / 4294967295;

  for (let ty = ty0; ty <= ty1; ty++) {
    for (let tx = tx0; tx <= tx1; tx++) {
      if (tx < 0 || ty < 0 || tx >= n || ty >= n) { continue; }

      const key = z + '/' + tx + '/' + ty;
      const list = LABEL_CACHE.get(key);

      if (list === undefined) {
        LABEL_CACHE.set(key, null);
        fetch('/labels/' + key)
          .then((r) => r.ok ? r.json() : [])
          .then((j) => { LABEL_CACHE.set(key, j); if (j.length) { schedule(); } })
          .catch(() => { LABEL_CACHE.set(key, []); });
        continue;
      }

      if (!list) { continue; }

      for (const l of list) {
        const left = l.x * scale - ox;
        const top = l.y * scale - oy;

        if (left < -160 || left > W + 160) { continue; }
        if (top < -40 || top > H + 40) { continue; }

        const el = document.createElement('span');
        el.className = 'lbl k' + l.k;
        el.style.left = left + 'px';
        el.style.top = top + 'px';
        el.textContent = l.t;   /* textContent: 地名里的 & < > 不会被当成 HTML */
        frag.appendChild(el);
      }
    }
  }

  labelLayer.replaceChildren(frag);
}

function render() {
  pending = false;

  center.lat = clampLat(center.lat);

  const W = view.clientWidth, H = view.clientHeight;
  const ox = worldX(center.lon, zoom) - W / 2;
  const oy = worldY(center.lat, zoom) - H / 2;
  const n = 1 << zoom;

  const tx0 = Math.floor(ox / 256), tx1 = Math.floor((ox + W) / 256);
  const ty0 = Math.floor(oy / 256), ty1 = Math.floor((oy + H) / 256);

  const frag = document.createDocumentFragment();

  for (let ty = ty0; ty <= ty1; ty++) {
    for (let tx = tx0; tx <= tx1; tx++) {
      if (tx < 0 || ty < 0 || tx >= n || ty >= n) { continue; }

      const left = tx * 256 - ox, top = ty * 256 - oy;
      const img = new Image();

      img.className = 'tile';
      img.style.left = left + 'px';
      img.style.top = top + 'px';
      img.alt = '';
      img.onerror = () => {
        if (!img.parentNode) { return; }
        const miss = document.createElement('div');
        miss.className = 'missing';
        miss.style.left = left + 'px';
        miss.style.top = top + 'px';
        miss.innerHTML = '<span>缺瓦片 ' + zoom + '/' + tx + '/' + ty + '</span>';
        img.replaceWith(miss);
      };
      img.src = '/tile/' + zoom + '/' + tx + '/' + ty + '.svg' +
                (simple ? '?s=1' : '');

      frag.appendChild(img);
    }
  }

  view.replaceChildren(frag);
  view.appendChild(labelLayer);

  if (HAS_LABELS && labelsOn) {
    renderLabels(zoom, ox, oy, tx0, tx1, ty0, ty1, n, W, H);
  } else {
    labelLayer.replaceChildren();
  }

  hudZ.textContent = 'z' + zoom;
  hudPos.textContent = center.lat.toFixed(5) + ', ' + center.lon.toFixed(5);

  try {
    history.replaceState(null, '', '#' + zoom + '/' +
      center.lat.toFixed(5) + '/' + center.lon.toFixed(5));
  } catch (e) { }
}

function schedule() {
  if (pending) { return; }
  pending = true;
  requestAnimationFrame(render);
}

/* ---- 拖动平移 ---- */
let drag = null;

view.addEventListener('pointerdown', (e) => {
  drag = { x: e.clientX, y: e.clientY, lat: center.lat, lon: center.lon };
  view.classList.add('dragging');
  view.setPointerCapture(e.pointerId);
});

view.addEventListener('pointermove', (e) => {
  if (!drag) { return; }
  const wx = worldX(drag.lon, zoom) - (e.clientX - drag.x);
  const wy = worldY(drag.lat, zoom) - (e.clientY - drag.y);
  center = { lat: latOf(wy, zoom), lon: lonOf(wx, zoom) };
  schedule();
});

view.addEventListener('pointerup', () => {
  drag = null;
  view.classList.remove('dragging');
});

/* ---- 滚轮缩放: 光标下的地点保持不动 ---- */
view.addEventListener('wheel', (e) => {
  e.preventDefault();

  const W = view.clientWidth, H = view.clientHeight;
  const mx = e.clientX, my = e.clientY - view.getBoundingClientRect().top;
  const wx = worldX(center.lon, zoom) + (mx - W / 2);
  const wy = worldY(center.lat, zoom) + (my - H / 2);

  const nz = clampZoom(zoom + (e.deltaY < 0 ? 1 : -1));
  if (nz === zoom) { return; }

  /* 光标处的经纬度必须按旧等级换算, 换到新等级后再定位,
     否则世界像素会被当成新等级的坐标, 视图跳到完全错误的地方。 */
  const lon0 = lonOf(wx, zoom), lat0 = latOf(wy, zoom);
  zoom = nz;

  const nwx = worldX(lon0, zoom) - (mx - W / 2);
  const nwy = worldY(lat0, zoom) - (my - H / 2);
  center = { lat: latOf(nwy, zoom), lon: lonOf(nwx, zoom) };
  schedule();
}, { passive: false });

/* ---- 键盘 ---- */
window.addEventListener('keydown', (e) => {
  const step = 120;
  const wx = worldX(center.lon, zoom), wy = worldY(center.lat, zoom);

  if (e.key === '+' || e.key === '=') { zoom = clampZoom(zoom + 1); }
  else if (e.key === '-' || e.key === '_') { zoom = clampZoom(zoom - 1); }
  else if (e.key === 'ArrowLeft') { center.lon = lonOf(wx - step, zoom); }
  else if (e.key === 'ArrowRight') { center.lon = lonOf(wx + step, zoom); }
  else if (e.key === 'ArrowUp') { center.lat = latOf(wy - step, zoom); }
  else if (e.key === 'ArrowDown') { center.lat = latOf(wy + step, zoom); }
  else { return; }

  e.preventDefault();
  schedule();
});

/* ---- 经纬度跳转 ---- */
goto.addEventListener('keydown', (e) => {
  if (e.key !== 'Enter') { return; }

  const m = goto.value.trim().split(/[,\\s]+/);
  const lat = parseFloat(m[0]), lon = parseFloat(m[1]);

  if (m.length < 2 || !isFinite(lat) || !isFinite(lon)) { return; }

  center = { lat: lat, lon: lon };
  goto.blur();
  schedule();
});

/* ---- 地址栏 hash ---- */
(function readHash() {
  const m = location.hash.replace(/^#/, '').split('/');

  if (m.length !== 3) { return; }

  const z = parseInt(m[0], 10), lat = parseFloat(m[1]), lon = parseFloat(m[2]);

  if (isFinite(z) && isFinite(lat) && isFinite(lon)) {
    zoom = clampZoom(z);
    center = { lat: lat, lon: lon };
  }
})();

window.addEventListener('resize', schedule);

zoom = clampZoom(zoom);
updateButtons();
schedule();
</script>
</body>
</html>
"""


class Handler(BaseHTTPRequestHandler):

    # 同一连接连续取瓦片, 避免每张图都重新建 TCP 连接
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        if self.path == "/":
            body = (HTML
                    .replace("__MINZ__", str(META["min_zoom"]))
                    .replace("__MAXZ__", str(META["max_zoom"]))
                    .replace("__ZOOM__", str(VIEW["zoom"]))
                    .replace("__LAT__", "%.6f" % VIEW["lat"])
                    .replace("__LON__", "%.6f" % VIEW["lon"])
                    .replace("__HASLABELS__",
                             "true" if META.get("label_tiles") else "false")
                    .replace("__BASEFILL__", BASE_FILL))
            self._send(200, "text/html; charset=utf-8", body.encode("utf-8"))
            return

        if self.path == "/meta":
            self._send(200, "application/json",
                       json.dumps(META).encode("utf-8"))
            return

        if self.path.startswith("/labels/"):
            # /labels/<z>/<x>/<y>
            parts = self.path.split("?")[0].split("/")

            if len(parts) == 5:
                try:
                    z = int(parts[2])
                    x = int(parts[3])
                    y = int(parts[4])
                except ValueError:
                    z = x = y = -1

                items = LABELS.get((z, x, y), [])
                body = json.dumps(
                    [{"x": wx, "y": wy, "k": kind, "t": text}
                     for wx, wy, kind, text in items],
                    ensure_ascii=False
                )
                self._send(200, "application/json; charset=utf-8",
                           body.encode("utf-8"))
                return

            self._send(404, "text/plain; charset=utf-8", b"no labels")
            return

        if self.path.startswith("/tile/"):
            # /tile/<z>/<x>/<y>.svg[?s=1]
            # s=1 请求简化图层, 对应设备端的 "V:/s/<z>/<x>/<y>.svg"
            path, _, query = self.path.partition("?")
            parts = path.split("/")
            simple = "s=1" in query.split("&")

            if len(parts) == 5 and parts[4].endswith(".svg"):
                try:
                    z = int(parts[2])
                    x = int(parts[3])
                    y = int(parts[4][:-4])
                except ValueError:
                    z = x = y = -1

                data = (read_simple_tile(z, x, y) if simple
                        else read_tile(z, x, y))

                if data is not None:
                    # 不给浏览器缓存: 重新生成 bin 后刷新页面就能看到新瓦片
                    self._send(200, "image/svg+xml", data)
                    return

            # 404 让浏览器触发 img.onerror, 页面上画出红框
            self._send(404, "text/plain; charset=utf-8", b"tile not found")
            return

        self._send(404, "text/plain; charset=utf-8", b"not found")

    def _send(self, code, ctype, data, cache="no-store"):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", cache)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, fmt, *args):
        pass


if __name__ == "__main__":
    if not os.path.exists(BIN_PATH):
        raise SystemExit("找不到文件: " + BIN_PATH)

    load_bin()
    ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
