
import os
import math
import struct
import time
from collections import defaultdict

import osmium
from shapely.geometry import (
    Point, LineString, MultiLineString, Polygon, MultiPolygon, box
)
from shapely.geometry.polygon import orient
from shapely.ops import polygonize, unary_union
from shapely.strtree import STRtree

try:
    # shapely 2.0+ 才有; 旧版本退化成 buffer(0)
    from shapely import make_valid as _shapely_make_valid
except ImportError:
    _shapely_make_valid = None


# ============================================================
# 配置：一般只需要修改这里
# ============================================================

INPUT_PBF = "zhuhai-261103.osm.pbf"
OUTPUT_BIN = "zhuhai.bin"

MIN_ZOOM = 12
MAX_ZOOM = 18
TILE_SIZE = 256

# 设备端单张瓦片的字节上限。解码器会把整张 SVG 读进 PSRAM，
# 超过上限时先加大建筑简化，再依次丢弃 POI、建筑；道路任何时候都不丢。
MAX_TILE_BYTES = 96 * 1024

# 部分 pyosmium 版本里 area 回调只交出闭合 way，不组装 multipolygon
# relation（Area 回调统计里 relation 恒为 0），大片绿地/水域/带院子的
# 建筑只要映射成 relation 就会整块消失。这里自己按 relation 成员拼环补上，
# 多读一遍 PBF；area 回调已经组装过的 relation 会按 id 去重。
ASSEMBLE_RELATION_AREAS = True

# 各要素首次出现的缩放级别（参考高德：缩得越小，画面越只保留骨架）。
# 建筑在低缩放级别只是几个像素的小色块，却占瓦片里绝大多数顶点，
# z14 起就画既拖慢解码/绘制又没有多少信息量，所以提到 16 级才出现。
MIN_FEATURE_ZOOM = {
    "building": 16,
    "poi": 15,
}

# 小路按 OSM highway 等级再细分首次出现的缩放级别。
# 主干道（ROAD_MAJOR_CLASSES）从 MIN_ZOOM 就画，低缩放下也有路网骨架；
# 居民路/未分类路默认 14 级出现；服务道路、小路 16 级；
# 步道/自行车道/台阶这类只在最大缩放级别出现。
MINOR_ROAD_MIN_ZOOM = 14
MINOR_ROAD_CLASS_MIN_ZOOM = {
    "service": 16,
    "track": 16,
    "pedestrian": 16,
    "busway": 16,
    "footway": 17,
    "path": 17,
    "steps": 17,
    "cycleway": 17,
    "corridor": 17,
    "via_ferrata": 17,
}


def feature_min_zoom(feature_type, tags):
    """要素第一次进入瓦片的缩放级别（参考高德的层级显隐）。

    比这个级别小的瓦片里根本不生成该几何，设备端连解析都省了。
    """

    if feature_type == "road_major":
        return MIN_ZOOM
    if feature_type == "road_minor":
        return MINOR_ROAD_CLASS_MIN_ZOOM.get(tags.get("highway"),
                                             MINOR_ROAD_MIN_ZOOM)
    return MIN_FEATURE_ZOOM.get(feature_type, MIN_ZOOM)

# 是否在瓦片里画 POI 圆点（商铺/餐馆/设施，红色小圆点）。
# 关掉后也不再收集这些节点，省掉它们的解析和瓦片生成开销；
# place=* 的地名节点不受影响，仍然用来生成地名标注。
# 注意这是写进瓦片 SVG 的图形，改了必须重新生成 nanping.bin 才生效。
POI_MARKERS_ENABLED = False

# 简化容差：当前缩放级别下 1 个瓦片像素的倍数。
# 值越小越精细，文件也越大。
SIMPLIFY_PIXELS = {
    "sea": 0.3,
    "road_major": 0.35,
    "road_minor": 0.35,
    "waterway": 0.35,
    "railway": 0.6,
    "pier": 0.6,
    "building": 0.6,
    "water": 0.4,
    "green": 0.4,
    "green_park": 0.4,
    "green_pitch": 0.4,
    "sand": 0.4,
    "land": 0.4,
    "commercial": 0.4,
    "industrial": 0.4,
}

# 建筑按缩放级别单独简化：低缩放级别建筑只有几个像素，
# 容差太小既费字节又看不清，这里随级别逐级放宽。
BUILDING_SIMPLIFY_PIXELS = {
    14: 1.2,
    15: 0.8,
    16: 0.6,
    17: 0.5,
    18: 0.4,
}

# 小于该面积（瓦片像素平方）的建筑直接不画。低缩放级别下它们只有
# 一两个像素，画出来只会让瓦片变大；高缩放级别基本不触发。
MIN_BUILDING_AREA_PX2 = {
    16: 4.0,    # z16 只留约 20 m² 以上的建筑, 小棚屋/车库不画
    17: 1.0,
    18: 0.3,
}

# 线状要素（道路/水系/铁路/码头）按扩边后的瓦片范围裁剪。
#
# 精确裁剪会让每条路都停在瓦片边界上，靠相邻瓦片各自那一半拼起来。只要设备端
# 在图像边缘的取整/抗锯齿有一点点偏差，接缝处就会露出一小段底色，看起来像路
# 断了。扩边几个像素让相邻瓦片在边界处直接重叠，接缝就不可见了。
TILE_LINE_CLIP_MARGIN_PX = 3.0

# 面状要素（地块/绿地/水域/建筑等）的扩边裁剪，作用和线状要素一样：
# 面要素现在都带可见描边，精确裁剪的话描边会沿着瓦片边界画出一圈线，
# 大块绿地/水面上就会出现瓦片网格。扩边后描边落在视口外，接缝不可见。
TILE_AREA_CLIP_MARGIN_PX = 3.0

# ---- 文字标注 ----
#
# 设备端不解析 SVG 里的 <text>：这个 lv_svg 版本的文字渲染要求工程注册一个
# get_font_path HAL，而固件里没有注册，所有文字都会被静默跳过。所以标注
# 单独打包成 bin 末尾的一节，由 map_tiles.c 用 LVGL label + FreeType 字体
# 画在地图上层。这样文字始终水平、不会被瓦片边界裁断，瓦片 SVG 也不会
# 因为文字而变大。
LABELS_ENABLED = True

# 每个瓦片最多打包几条标注。设备端按这里的顺序（kind 小的优先）取前几条
# 显示，多余的丢弃。
LABEL_MAX_PER_TILE = 10

# 名称最长字节数（UTF-8）。设备端每条标注的文本缓冲是 40 字节，超长按
# 字符边界截断。
LABEL_MAX_NAME_BYTES = 40

# 各类要素第一次出现标注的缩放级别
LABEL_MIN_ZOOM = {
    "place": MIN_ZOOM,
    "road_major": 13,
    "water": 13,
    "green": 14,
    "green_park": 14,
    "road_minor": 15,
    "waterway": 15,
    "building": 17,
}

# 线状要素在瓦片里至少要有这么长（像素）才放标注，避免路口附近的小碎段
# 上挤满重复的路名。
LABEL_MIN_LINE_PX = 64.0

# 面状要素（水域/绿地）在图上的最小边长（像素），太小的池塘不标名。
LABEL_MIN_AREA_PX = 28.0

# 建筑普遍比湖泊小得多，单独放宽门槛，否则 z17/z18 上一栋学校也标不出来。
LABEL_MIN_BUILDING_PX = 14.0

# 标注种类，数字同时是显示优先级（小的先显示）。设备端 map_tiles.c 的
# MAP_LABEL_KIND_* 必须和这里保持一致。
LABEL_KIND_PLACE = 0        # 地名（place=* 节点）
LABEL_KIND_ROAD_MAJOR = 1
LABEL_KIND_WATER = 2
LABEL_KIND_GREEN = 3
LABEL_KIND_POI = 4          # 保留编号给旧 bin，新的转换不再生成
LABEL_KIND_ROAD_MINOR = 5
LABEL_KIND_BUILDING = 6     # 有名建筑（学校/医院/商场等）

LABEL_KIND_BY_TYPE = {
    "road_major": LABEL_KIND_ROAD_MAJOR,
    "road_minor": LABEL_KIND_ROAD_MINOR,
    "water": LABEL_KIND_WATER,
    "waterway": LABEL_KIND_WATER,
    "green": LABEL_KIND_GREEN,
    "green_park": LABEL_KIND_GREEN,
    "green_pitch": LABEL_KIND_GREEN,
    "building": LABEL_KIND_BUILDING,
}

# 主干道断口修补半径（米）。
#
# OSM 里同一条路常被拆成多个 Way，路口处的上下游 Way 经常不共享节点，两条
# 黄线在图上只差几米却没接上；双向车道（情侣南路、景山路等）本身更是两条相距
# 8~10 m 的独立 Way。放大后黄色主干道中间就会缺一小段，而且两条黄线的断口
# 不在同一条横线上。白色的次干道又细又淡，同样的断口几乎看不出来。
#
# 这里把悬空的主干道端点连到半径内最近的其他主干道几何上：
#   0        关闭修补
#   10~15    只补真正挨在一起的路口，最保守
#   20       默认值，兼顾双向车道
#   30+      容易把本来不相干的两条路强行连起来
ROAD_WELD_METERS = 20.0

# 路径坐标小数位。0.1 px 在任何缩放下都足够，能省不少字节。
COORD_PRECISION = 1

# 单条 <path> 的顶点数上限。
#
# 同一图层的要素会合并成少量 path 以省掉重复的 fill/stroke 属性，但合并不能
# 无限做下去：设备端把每条 path 展开成 int16 计数的段流（上限 32767 字节），
# 描边轮廓按每顶点 25~125 字节生成，顶点一多就会撞上上限。段流被截断时道路
# 会断在半路，长度回绕时则会画出乱线。按顶点数分块后单条 path 的段流稳定在
# 20 KB 以内。
MAX_PATH_POINTS = 200

# Web Mercator 世界范围
WEB_MERCATOR_LIMIT = 20037508.342789244
WORLD_SIZE = WEB_MERCATOR_LIMIT * 2

# BIN 文件格式
MAGIC = b"JLMAP001"
VERSION = 1

# 文件头：48 字节
# magic[8], version, tile_size, min_zoom, max_zoom,
# tile_count, label_offset, index_offset, data_offset
#
# label_offset 指向文件末尾的标注节（见 LABEL_SECTION_HEADER_FORMAT）；
# 没有标注时写 0，老版本设备会忽略它，照常显示瓦片。
HEADER_FORMAT = "<8sIIIIIIQQ"

# 索引：24 字节
# zoom(uint8), padding(3), x(uint32), y(uint32),
# offset(uint64), size(uint32)
INDEX_FORMAT = "<B3xIIQI"

# 标注节：先是 8 字节节头，再是标注瓦片索引，最后是标注数据。
# 节头: entry_count(uint32), data_rel(uint32)  data_rel 相对节起点
LABEL_SECTION_HEADER_FORMAT = "<II"
# 标注瓦片索引：16 字节
# zoom(uint8), padding(3), x(uint32), y(uint32),
# offset(uint32, 相对标注数据区), size(uint32)
LABEL_TILE_FORMAT = "<B3xIIII"
# 单条标注：12 字节 + 变长 UTF-8 文本（不带 '\0'）
# world_x(uint32), world_y(uint32), kind(uint8), len(uint8), padding(2)
LABEL_RECORD_FORMAT = "<IIBBxx"


# ============================================================
# 坐标转换
# ============================================================

def lonlat_to_mercator(lon, lat):
    """经纬度转 Web Mercator 米制坐标。"""

    lat = max(-85.05112878, min(85.05112878, lat))

    x = WEB_MERCATOR_LIMIT * lon / 180.0

    y = math.log(
        math.tan(math.pi / 4.0 + math.radians(lat) / 2.0)
    )

    y = y * WEB_MERCATOR_LIMIT / math.pi

    return x, y


def mercator_to_tile(x, y, zoom):
    """Web Mercator 坐标转 XYZ 瓦片编号。"""

    count = 1 << zoom

    tx = int((x + WEB_MERCATOR_LIMIT) / WORLD_SIZE * count)
    ty = int((WEB_MERCATOR_LIMIT - y) / WORLD_SIZE * count)

    tx = max(0, min(count - 1, tx))
    ty = max(0, min(count - 1, ty))

    return tx, ty


def get_tile_bounds(zoom, x, y):
    """获取瓦片对应的 Web Mercator 范围。"""

    count = 1 << zoom
    tile_size_m = WORLD_SIZE / count

    left = -WEB_MERCATOR_LIMIT + x * tile_size_m
    right = left + tile_size_m

    top = WEB_MERCATOR_LIMIT - y * tile_size_m
    bottom = top - tile_size_m

    return left, bottom, right, top


def get_tile_pixel_size(zoom):
    """一个瓦片像素在该缩放级别下对应的 Web Mercator 米数。"""

    return WORLD_SIZE / ((1 << zoom) * TILE_SIZE)


# ============================================================
# OSM 要素分类
# ============================================================

# 线状要素；其余都是面状要素（建筑、水面、地块等）。
LINE_TYPES = {
    "road_major",
    "road_minor",
    "waterway",
    "railway",
    "pier",
}

# 主要道路用暖黄色，其余道路用白色，视觉上接近常见地图 App。
ROAD_MAJOR_CLASSES = {
    "motorway", "trunk", "primary", "secondary", "tertiary",
    "motorway_link", "trunk_link", "primary_link",
    "secondary_link", "tertiary_link",
}

WATER_NATURAL = {"water", "bay"}
WATER_LEISURE = {"swimming_pool"}
WATER_LANDUSE = {"reservoir", "basin"}

# 绿地按用途分成三个色阶：公园/花园、运动场地常用单独的浅色/深色画大块
# 林地之上，否则 park 嵌在 forest 里时同色叠加，边界完全看不出来。
GREEN_NATURAL = {"wood", "grass", "scrub", "heath", "wetland"}
GREEN_LANDUSE = {
    "forest", "grass", "meadow", "recreation_ground", "village_green",
    "orchard", "vineyard", "cemetery", "allotments", "flowerbed",
}
GREEN_PARK_LEISURE = {
    "park", "garden", "common", "dog_park", "golf_course", "nature_reserve",
}
GREEN_PITCH_LEISURE = {
    "pitch", "playground", "stadium", "track",
}

COMMERCIAL_LANDUSE = {"commercial", "retail", "religious"}
INDUSTRIAL_LANDUSE = {
    "industrial", "railway", "garages", "military", "quarry", "landfill",
}
# 这些 amenity 通常代表成片用地，按普通地块的浅色画出来。
AMENITY_LAND = {
    "school", "university", "college", "kindergarten", "hospital",
    "community_centre", "place_of_worship", "marketplace", "bus_station",
    "fuel", "cemetery", "prison", "police", "fire_station",
}

SAND_NATURAL = {"sand", "beach", "shingle"}
SAND_LEISURE = {"beach_resort"}

RAILWAY_CLASSES = {
    "rail", "light_rail", "subway", "tram", "construction", "proposed",
}
PIER_MAN_MADE = {"pier", "breakwater", "groyne"}


def classify_way(tags, is_closed):
    """根据 OSM 标签判断 Way/Area 的图层类型。"""

    highway = tags.get("highway")
    building = tags.get("building")
    natural = tags.get("natural")
    landuse = tags.get("landuse")
    waterway = tags.get("waterway")
    leisure = tags.get("leisure")
    amenity = tags.get("amenity")
    railway = tags.get("railway")
    man_made = tags.get("man_made")

    # 道路：主次两级，始终保留
    if highway:
        if highway in ROAD_MAJOR_CLASSES:
            return "road_major"
        return "road_minor"

    # 建筑
    if building and is_closed:
        return "building"

    # 铁路、码头等线状设施
    if railway in RAILWAY_CLASSES:
        return "railway"

    if man_made in PIER_MAN_MADE:
        return "pier"

    # 河流、沟渠等线状水系
    if waterway:
        return "waterway"

    # 以下是面状要素，未闭合的忽略
    if not is_closed:
        return None

    # 水域
    if (natural in WATER_NATURAL
            or landuse in WATER_LANDUSE
            or leisure in WATER_LEISURE
            or tags.get("water")):
        return "water"

    # 沙滩
    if natural in SAND_NATURAL or leisure in SAND_LEISURE:
        return "sand"

    # 绿地：先判断 leisure，公园/运动场地会叠在林地之上，用不同色阶区分
    if leisure in GREEN_PITCH_LEISURE:
        return "green_pitch"

    if leisure in GREEN_PARK_LEISURE:
        return "green_park"

    if landuse in GREEN_LANDUSE or natural in GREEN_NATURAL:
        return "green"

    # 商业、工业用地
    if landuse in COMMERCIAL_LANDUSE:
        return "commercial"

    if landuse in INDUSTRIAL_LANDUSE or amenity in ("parking", "parking_space"):
        return "industrial"

    # 其余成片用地（residential/construction/farmland/学校/医院等）
    if landuse or leisure or amenity in AMENITY_LAND:
        return "land"

    return None


def way_coords(way):
    """Way 的节点位置转 Mercator 坐标，任一节点没有位置时返回 None。"""

    coords = []

    for node in way.nodes:
        if not node.location.valid():
            return None

        coords.append(
            lonlat_to_mercator(node.lon, node.lat)
        )

    return coords


def get_way_geometry(way):
    """将 OSM Way 转为 Shapely 几何对象。"""

    coords = way_coords(way)

    if coords is None or len(coords) < 2:
        return None

    tags = way.tags
    is_closed = len(coords) >= 4 and coords[0] == coords[-1]

    feature_type = classify_way(tags, is_closed)

    if feature_type is None:
        return None

    try:
        if feature_type in LINE_TYPES:
            geom = LineString(coords)
        else:
            if not is_closed:
                return None

            geom = Polygon(coords)

            if not geom.is_valid:
                geom = geom.buffer(0)

            if geom.is_empty:
                return None

        if geom.is_empty:
            return None

        return feature_type, geom, tags

    except Exception:
        return None


# ============================================================
# OSM 数据读取
# ============================================================

def ring_to_coords(ring):
    """pyosmium 的环（NodeRef 列表）转成 Mercator 坐标。"""

    coords = []

    for node in ring:
        loc = node.location

        if not loc.valid():
            return None

        coords.append(lonlat_to_mercator(loc.lon, loc.lat))

    return coords


def area_to_geometry(area):
    """把 pyosmium 的 area（多外环 + 内环）转成 Shapely 几何。

    单个外环/内环损坏时只跳过那一块，不再整个 area 作废：multipolygon
    relation 里只要有一个环自相交，整个大片绿地/水域就会凭空消失。
    """

    polygons = []

    for outer in area.outer_rings():
        outer_coords = ring_to_coords(outer)

        if outer_coords is None or len(outer_coords) < 4:
            continue

        holes = []

        for inner in area.inner_rings(outer):
            inner_coords = ring_to_coords(inner)

            if inner_coords is not None and len(inner_coords) >= 4:
                holes.append(inner_coords)

        poly = None

        try:
            poly = Polygon(outer_coords, holes)

            if not poly.is_valid:
                poly = poly.buffer(0)

            # 内环贴着外环或内环互相重叠时，buffer(0) 可能把整块面消掉，
            # 退化成不带洞的外环，至少保证这块地/水面还在。
            if poly.is_empty:
                poly = Polygon(outer_coords).buffer(0)

        except Exception:
            poly = None

        if poly is None or poly.is_empty:
            continue

        # buffer(0) 可能返回 MultiPolygon/GeometryCollection，拆成单个 Polygon
        if poly.geom_type == "Polygon":
            parts = [poly]
        else:
            parts = list(getattr(poly, "geoms", []))

        for part in parts:
            if part.geom_type == "Polygon" and not part.is_empty:
                polygons.append(part)

    if not polygons:
        return None

    geom = polygons[0] if len(polygons) == 1 else MultiPolygon(polygons)

    if not geom.is_valid:
        geom = geom.buffer(0)

    return geom


class OSMHandler(osmium.SimpleHandler):

    def __init__(self):
        super().__init__()

        self.features = []
        self.counts = defaultdict(int)

        # 海岸线不参与绘制，单独收起来推导海面（见 generate_sea_layers）。
        self.coastlines = []

        # area 回调诊断：pyosmium 是否真的把 multipolygon relation 组装出来、
        # 每个 area 最后是加进去了还是被跳过了（原因）。
        self.area_stats = defaultdict(int)
        self.relation_areas = []
        self.skipped_areas = []

    def way(self, way):
        # 海岸线不进 features（不绘制），单独收集起来生成海面图层
        if way.tags.get("natural") == "coastline":
            coords = way_coords(way)

            if coords is not None and len(coords) >= 2:
                self.coastlines.append(LineString(coords))

            return

        result = get_way_geometry(way)

        if result is None:
            return

        feature_type, geom, tags = result

        self.features.append(
            (feature_type, geom, dict(tags))
        )

        self.counts[feature_type] += 1

    def node(self, node):
        # 只处理有意义的 POI 节点
        if not node.location.valid():
            return

        is_place = bool(node.tags.get("place"))

        # POI 圆点和 POI 文字都关掉时，非地名节点没有任何用途
        if not is_place and not POI_MARKERS_ENABLED:
            return

        if not (
            is_place
            or node.tags.get("amenity")
            or node.tags.get("shop")
            or node.tags.get("tourism")
            or node.tags.get("historic")
        ):
            return

        x, y = lonlat_to_mercator(
            node.location.lon,
            node.location.lat
        )

        self.features.append(
            ("poi", Point(x, y), dict(node.tags))
        )

        self.counts["poi"] += 1

    def area(self, area):
        # 闭合 way 已经由 way() 处理，这里只补充 multipolygon relation，
        # 否则大型地块/水体/建筑只要映射成 relation 就会整块丢失。
        self.area_stats["total"] += 1

        if area.from_way:
            self.area_stats["from_way"] += 1
            return

        self.area_stats["relation"] += 1

        feature_type = classify_way(area.tags, True)

        if feature_type is None or feature_type in LINE_TYPES:
            self.area_stats["unclassified"] += 1
            return

        try:
            geom = area_to_geometry(area)
        except Exception as exc:
            self.area_stats["exception"] += 1
            self.skipped_areas.append(
                (area.id, dict(area.tags), f"exception: {exc!r}")
            )
            return

        if geom is None or geom.is_empty:
            self.area_stats["empty"] += 1
            self.skipped_areas.append(
                (area.id, dict(area.tags), "empty geometry")
            )
            return

        self.features.append(
            (feature_type, geom, dict(area.tags))
        )

        self.counts[feature_type] += 1
        self.relation_areas.append(
            (area.id, feature_type, dict(area.tags))
        )


# ============================================================
# multipolygon relation 自行组装
# ============================================================
#
# 不依赖 pyosmium 的 area 回调：直接读 relation 的成员 way，把 way 首尾
# 相接拼成闭合环，再按 role 分成外环/内环生成多边形。只处理能映射到
# 面图层（绿地/水域/建筑/地块等）的 relation。

class MultiPolygonCollector(osmium.SimpleHandler):

    def __init__(self):
        super().__init__()

        self.relations = []      # (id, 图层, tags, [(way id, role), ...])
        self.way_points = {}     # way id -> Mercator 坐标列表

    def relation(self, rel):
        if rel.tags.get("type") not in ("multipolygon", "boundary"):
            return

        feature_type = classify_way(rel.tags, True)

        if feature_type is None or feature_type in LINE_TYPES:
            return

        members = []

        for member in rel.members:
            # pyosmium 里 member.type 是 'n'/'w'/'r'
            if member.type in ("w", 1):
                members.append((member.ref, member.role))

        if members:
            self.relations.append(
                (rel.id, feature_type, dict(rel.tags), members)
            )

    def way(self, way):
        coords = way_coords(way)

        if coords is not None:
            self.way_points[way.id] = coords


def chain_rings(way_ids, way_points):
    """把一组 way 按端点首尾相接拼成闭合环，返回坐标列表的列表。"""

    chains = []

    for way_id in way_ids:
        coords = way_points.get(way_id)

        if coords is not None and len(coords) >= 2:
            chains.append(list(coords))

    rings = []

    while chains:
        chain = chains.pop(0)

        changed = True

        while chain[0] != chain[-1] and changed:
            changed = False

            for i, other in enumerate(chains):
                if chain[-1] == other[0]:
                    chain.extend(other[1:])
                elif chain[-1] == other[-1]:
                    chain.extend(reversed(other[:-1]))
                elif chain[0] == other[-1]:
                    chain = other[:-1] + chain
                elif chain[0] == other[0]:
                    chain = list(reversed(other[1:])) + chain
                else:
                    continue

                chains.pop(i)
                changed = True
                break

        if len(chain) >= 4 and chain[0] == chain[-1]:
            rings.append(chain)

    return rings


def polygon_from_rings(outer_coords, hole_coords):
    """由外环、内环构造有效 Polygon，失败时退化成不带洞的外环。"""

    try:
        poly = Polygon(outer_coords, hole_coords)

        if not poly.is_valid:
            poly = poly.buffer(0)

        if poly.is_empty:
            poly = Polygon(outer_coords).buffer(0)

        if poly.is_empty:
            return None

        return poly

    except Exception:
        return None


def relation_area_geometry(members, way_points):
    """按 relation 成员组装出 Shapely 几何，失败返回 None。"""

    outer_ids = [wid for wid, role in members if role in ("", "outer")]
    inner_ids = [wid for wid, role in members if role == "inner"]

    outers = chain_rings(outer_ids, way_points)

    if not outers:
        return None

    inners = chain_rings(inner_ids, way_points)

    if len(outers) == 1:
        hole_groups = [inners]
    else:
        # 多个外环时，按内环第一个点落在哪个外环里分配
        hole_groups = [[] for _ in outers]

        for ring in inners:
            probe = Point(ring[0])

            for i, outer in enumerate(outers):
                try:
                    if Polygon(outer).contains(probe):
                        hole_groups[i].append(ring)
                        break
                except Exception:
                    continue

    polygons = []

    for outer, holes in zip(outers, hole_groups):
        poly = polygon_from_rings(outer, holes)

        if poly is None:
            continue

        if poly.geom_type == "Polygon":
            parts = [poly]
        else:
            parts = list(getattr(poly, "geoms", []))

        for part in parts:
            if part.geom_type == "Polygon" and not part.is_empty:
                polygons.append(part)

    if not polygons:
        return None

    return polygons[0] if len(polygons) == 1 else MultiPolygon(polygons)


def assemble_relation_areas(handler, pbf_path):
    """自行组装 multipolygon，把结果补进 handler.features。

    area 回调已经组装过的 relation 按 id 去重，不会重复添加。
    返回 {图层: 新增数量}。
    """

    collector = MultiPolygonCollector()

    collector.apply_file(
        pbf_path,
        locations=True,
        idx="flex_mem"
    )

    handled = {area_id for area_id, _, _ in handler.relation_areas}

    added = defaultdict(int)

    for rel_id, feature_type, tags, members in collector.relations:

        if rel_id in handled:
            continue

        try:
            geom = relation_area_geometry(members, collector.way_points)
        except Exception:
            continue

        if geom is None or geom.is_empty:
            continue

        handler.features.append((feature_type, geom, tags))
        handler.counts[feature_type] += 1
        handler.relation_areas.append((rel_id, feature_type, tags))
        added[feature_type] += 1

    return added


# ============================================================
# 拓扑修补：缝合主干道断口
# ============================================================

def weld_road_ends(features, snap_meters=ROAD_WELD_METERS, layer="road_major"):
    """把悬空的 layer 端点在 snap_meters 内连到最近的其他同层线状要素上。

    直接改 features 里的几何（在端点后追加一个坐标），不改变要素的
    图层和标签。返回 (已修补端点数, 半径内找不到目标的悬空端点数)。

    修补点全部基于修补前的几何计算，避免连锁吸附把短距离的路越拉越长。
    """

    if snap_meters <= 0:
        return 0, 0

    idx = [
        i for i, (ft, geom, _) in enumerate(features)
        if ft == layer and isinstance(geom, LineString) and len(geom.coords) >= 2
    ]

    if len(idx) < 2:
        return 0, 0

    tree = STRtree([features[i][1] for i in idx])
    welds = []
    missed = 0

    for pos, i in enumerate(idx):

        coords = list(features[i][1].coords)

        for end in (0, -1):

            point = Point(coords[end])
            best = None

            # query 用缓冲区包围盒粗筛，距离再精确判断一次。
            for cand in tree.query(point.buffer(snap_meters)):

                cand = int(cand)

                if cand == pos:
                    continue

                other = features[idx[cand]][1]
                dist = other.distance(point)

                if best is None or dist < best[0]:
                    best = (dist, other)

            if best is None or best[0] > snap_meters:
                missed += 1
                continue

            dist, other = best

            # 端点已经落在别的路上，本来就连着，不用补。
            if dist <= 0.01:
                continue

            target = other.interpolate(other.project(point))
            welds.append((i, end, (target.x, target.y)))

    for i, end, target in welds:
        ft, geom, tags = features[i]
        coords = list(geom.coords)

        if end == 0:
            coords.insert(0, target)
        else:
            coords.append(target)

        features[i] = (ft, LineString(coords), tags)

    return len(welds), missed


# ============================================================
# SVG 样式（配色向常见手机地图靠拢）
# ============================================================

# 瓦片底色。底色不再逐瓦片写进 SVG，由设备端地图容器铺一次
# （map_tiles.c 的 MAP_BASE_FILL_COLOR），改这里时两边要同步。
BASE_FILL = "#f1eee6"

# 配色参考高德默认样式：水/绿地用较高饱和度，面要素之间拉开明度差，
# 三类"浅底"（底色 → 成片用地 → 建筑）一层比一层深，白色道路叠在上面
# 才有对比。面状图层的描边比填充明显深一些：同色/同类多边形叠在一起时
# （公园压着林地、水面压着水面、relation 面和 way 面重叠……），只靠填充
# 色分不出来，有了描边就能看清各自的边界。线宽在 layer_to_svg 里还会按
# 缩放级别放大。
STYLES = {
    # 海面由海岸线方向推导出来（OSM 里没有海的封闭面），没有描边，
    # 免得沿着海岸线多出一条和内陆水体不一样的边。见 generate_sea_layers()。
    "sea": {
        "fill": "#8ec8ee",
        "stroke": "none",
        "width": 0.0
    },
    "land": {
        "fill": "#e9e4d8",
        "stroke": "#cbc3b4",
        "width": 0.6
    },
    "commercial": {
        "fill": "#f9ded4",
        "stroke": "#e8b2a0",
        "width": 0.6
    },
    "industrial": {
        "fill": "#e2dfd4",
        "stroke": "#c4beae",
        "width": 0.6
    },
    "sand": {
        "fill": "#f6dda0",
        "stroke": "#dfbd6e",
        "width": 0.6
    },
    "green": {
        "fill": "#bfe3a1",
        "stroke": "#8ec069",
        "width": 0.6
    },
    "green_park": {
        "fill": "#d7efbd",
        "stroke": "#a4d17f",
        "width": 0.6
    },
    "green_pitch": {
        "fill": "#a8da88",
        "stroke": "#77b353",
        "width": 0.6
    },
    "water": {
        "fill": "#8ec8ee",
        "stroke": "#5ea3d4",
        "width": 0.6
    },
    "waterway": {
        "fill": "none",
        "stroke": "#72b7e2",
        "width": 1.4
    },
    "railway": {
        "fill": "none",
        "stroke": "#a49d90",
        "width": 1.0
    },
    "pier": {
        "fill": "none",
        "stroke": "#bcb3a3",
        "width": 1.2
    },
    "building": {
        "fill": "#ddd7ca",
        "stroke": "#c1b9aa",
        "width": 0.4
    },
    "road_major": {
        "fill": "none",
        "stroke": "#f6cc55",
        "width": 2.2
    },
    "road_minor": {
        "fill": "none",
        "stroke": "#ffffff",
        "width": 1.6
    },
    "poi": {
        "fill": "#e8552f",
        "stroke": "#ffffff",
        "width": 0.7
    }
}

# 瓦片在设备上按 256x256 原尺寸显示，SVG 里的线宽就是屏幕像素。
# 线宽不随缩放变化的话，放大地图后道路会显得越来越细；这里按级别放大，
# 以 16 级为基准（与 STYLES 里的宽度对应）。
WIDTH_SCALE_BY_ZOOM = {
    12: 0.5,
    13: 0.55,
    14: 0.65,
    15: 0.8,
    16: 1.0,
    17: 1.35,
    18: 1.8,
}

# 道路单独一套宽度（瓦片内像素）。常见手机地图（高德/百度）的效果是：
# 12~14 级只有主干道，黄色线条就足够粗、能一眼看出路网骨架；
# 15 级起支路出现，但不抢主干道；每升一级主干道约加 0.5~0.6px，
# 到 18 级主干道接近 5px、支路 3px 多，和地图 App 放大后的观感一致。
# 其余图层仍按 WIDTH_SCALE_BY_ZOOM 缩放。
ROAD_WIDTH_BY_ZOOM = {
    12: {"road_major": 2.4, "road_minor": 1.8},
    13: {"road_major": 2.6, "road_minor": 1.9},
    14: {"road_major": 2.8, "road_minor": 2.0},
    15: {"road_major": 3.2, "road_minor": 2.2},
    16: {"road_major": 3.6, "road_minor": 2.6},
    17: {"road_major": 4.2, "road_minor": 3.0},
    18: {"road_major": 4.8, "road_minor": 3.4},
}


def coords_to_svg_path(coords, left, top, scale):
    """将地图坐标转换成瓦片内 SVG 路径。"""

    result = []

    for i, (x, y) in enumerate(coords):
        px = (x - left) * scale
        py = (top - y) * scale

        if i == 0:
            result.append(f"M{px:.{COORD_PRECISION}f},{py:.{COORD_PRECISION}f}")
        else:
            result.append(f"L{px:.{COORD_PRECISION}f},{py:.{COORD_PRECISION}f}")

    return " ".join(result)


def polygon_to_svg(poly, left, top, scale):
    """Polygon 转 SVG path，包含内部环。"""

    # 统一环方向（外环逆时针、内环顺时针），配合 nonzero 填充规则。
    # 同层多个多边形会合并进一条 path，evenodd 会把重叠区域互相抵消成洞。
    poly = orient(poly, sign=1.0)

    paths = []

    paths.append(
        coords_to_svg_path(
            poly.exterior.coords, left, top, scale
        ) + " Z"
    )

    for ring in poly.interiors:
        paths.append(
            coords_to_svg_path(
                ring.coords, left, top, scale
            ) + " Z"
        )

    return " ".join(paths)


def collect_geometry(geom, left, top, scale, points, lines, polygons):
    """把几何对象拆分到点/线/面三个列表，供同图层合并输出。"""

    if geom.is_empty:
        return

    geom_type = geom.geom_type

    if geom_type == "Point":
        points.append(
            ((geom.x - left) * scale, (top - geom.y) * scale)
        )

    elif geom_type in ("LineString", "LinearRing"):
        lines.append(
            coords_to_svg_path(geom.coords, left, top, scale)
        )

    elif geom_type == "Polygon":
        polygons.append(
            polygon_to_svg(geom, left, top, scale)
        )

    elif geom_type.startswith("Multi") or geom_type == "GeometryCollection":
        for part in geom.geoms:
            collect_geometry(
                part, left, top, scale, points, lines, polygons
            )


def count_path_points(path_data):
    """统计 SVG path 数据里的顶点数（M/L 指令各带一个点）。"""

    return path_data.count("M") + path_data.count("L")


def chunk_path_data(path_datas, max_points):
    """按顶点数把多条 path 数据打包成多块，每块单独输出一个 <path>。"""

    chunks = []
    current = []
    points = 0

    for data in path_datas:
        count = count_path_points(data)

        # 超过上限就另起一条 path，避免设备端段流长度溢出
        if current and points + count > max_points:
            chunks.append(" ".join(current))
            current = []
            points = 0

        current.append(data)
        points += count

    if current:
        chunks.append(" ".join(current))

    return chunks


def split_line_path(path_data, max_points):
    """把过长的折线切成多段，相邻段共用一个端点，圆头端帽能盖住接缝。"""

    tokens = path_data.split(" ")

    if len(tokens) <= max_points:
        return [path_data]

    pieces = []
    start = 0

    while start < len(tokens) - 1:
        end = min(start + max_points, len(tokens))
        piece = tokens[start:end]

        # 每一段都要有自己的 MOVE 指令，起点与上一段末点重合
        piece[0] = "M" + piece[0][1:]
        pieces.append(" ".join(piece))
        start = end - 1

    return pieces


def layer_to_svg(geoms, feature_type, left, top, scale, width_scale=1.0,
                 width_override=None):
    """把同一图层的要素合并成少量 SVG 元素。

    逐要素输出时每个 path 都要重复一遍 fill/stroke 属性，
    低缩放级别的瓦片里要素数量很多，属性开销会远大于坐标本身。
    但单条 path 的顶点数要受 MAX_PATH_POINTS 限制，否则设备端的
    段流会溢出，见该常量的说明。

    width_scale 按缩放级别放大线宽和 POI 圆点半径；
    width_override 直接指定线宽（道路用 ROAD_WIDTH_BY_ZOOM）。
    """

    style = STYLES[feature_type]

    fill = style["fill"]
    stroke = style["stroke"]

    if width_override is not None:
        width = round(width_override, 2)
    else:
        width = round(style["width"] * width_scale, 2)

    poi_radius = round(2.5 * width_scale, 2)

    # 低缩放级别线宽会缩到 1px 以下，设备上可能时隐时现，保底 1px。
    if fill == "none":
        width = max(width, 1.0)

    points = []
    lines = []
    polygons = []

    for geom in geoms:
        collect_geometry(
            geom, left, top, scale, points, lines, polygons
        )

    elements = []

    # 描边轮廓在设备端是 CPU 生成的: 圆角拐点/圆帽每个顶点都要画一个
    # 8~24 段的圆, 这是矢量地图帧率的最大开销。这里统一用 miter + butt,
    # 拐点只补一个四边形, 线头不补几何; 线要素在瓦片外扩 3px 裁剪
    # (TILE_LINE_CLIP_MARGIN_PX), 平头端不会在瓦片接缝处留缺口。
    # miter 超过默认 miterlimit(4) 时设备端会自动退化成斜切, 不会拉出长尖刺。
    for poly_data in chunk_path_data(polygons, MAX_PATH_POINTS):
        elements.append(
            f'<path d="{poly_data}" fill="{fill}" '
            f'stroke="{stroke}" stroke-width="{width}" '
            f'stroke-linejoin="miter" fill-rule="nonzero"/>'
        )

    line_parts = []

    for line_data in lines:
        line_parts.extend(split_line_path(line_data, MAX_PATH_POINTS))

    for line_data in chunk_path_data(line_parts, MAX_PATH_POINTS):
        elements.append(
            f'<path d="{line_data}" fill="none" '
            f'stroke="{stroke}" stroke-width="{width}" '
            f'stroke-linecap="butt" stroke-linejoin="miter"/>'
        )

    for px, py in points:
        elements.append(
            f'<circle cx="{px:.{COORD_PRECISION}f}" cy="{py:.{COORD_PRECISION}f}" '
            f'r="{poi_radius}" fill="{fill}" stroke="{stroke}" '
            f'stroke-width="{width}"/>'
        )

    return elements


# ============================================================
# 生成 XYZ SVG 瓦片
# ============================================================

def repair_geometry(geom, feature_type):
    """把 GEOS 处理不了的坏几何修成可参与裁剪的形状。

    OSM 数据质量因地区而异: 自相交的多边形、首尾点重复的线在城中村/工业区
    很常见, buffer(0) 不一定能修干净。这里先试 shapely 2.0 的 make_valid,
    再退到 buffer(0); 只保留和原要素同类的部分, 免得下游拿到
    GeometryCollection 这类意外的类型。修不好返回 None, 由调用方跳过。
    """

    candidates = []

    if _shapely_make_valid is not None:
        try:
            candidates.append(_shapely_make_valid(geom))
        except Exception:
            pass

    try:
        candidates.append(geom.buffer(0))
    except Exception:
        pass

    if feature_type in LINE_TYPES:
        want = ("LineString", "MultiLineString")
    else:
        want = ("Polygon", "MultiPolygon")

    for cand in candidates:

        if cand is None or cand.is_empty:
            continue

        if cand.geom_type in want:
            return cand

        # make_valid 可能返回 GeometryCollection, 把同类部分拼回去
        parts = [
            g for g in getattr(cand, "geoms", ())
            if g.geom_type in want and not g.is_empty
        ]

        if not parts:
            continue

        if len(parts) == 1:
            return parts[0]

        return (MultiLineString(parts) if want[0] == "LineString"
                else MultiPolygon(parts))

    return None


def clip_geometry(geom, clip_box, feature_type):
    """把几何裁到瓦片范围; 遇到拓扑异常就修一次重试, 仍失败返回 None。

    单条坏要素只应丢掉它自己, 不能让整个转换因为一条数据而中止。
    """

    try:
        if geom.intersects(clip_box):
            return geom.intersection(clip_box)
        return None
    except Exception:
        pass

    fixed = repair_geometry(geom, feature_type)

    if fixed is None:
        return None

    try:
        if fixed.intersects(clip_box):
            return fixed.intersection(clip_box)
    except Exception:
        pass

    return None


def generate_tiles(features):
    tiles = defaultdict(list)

    for feature_type, geom, tags in features:

        if geom.is_empty:
            continue

        minx, miny, maxx, maxy = geom.bounds

        for zoom in range(MIN_ZOOM, MAX_ZOOM + 1):

            if zoom < feature_min_zoom(feature_type, tags):
                continue

            count = 1 << zoom

            x1, y1 = mercator_to_tile(minx, maxy, zoom)
            x2, y2 = mercator_to_tile(maxx, miny, zoom)

            # 防止边界几何导致遍历范围异常
            x1 = max(0, min(count - 1, x1))
            x2 = max(0, min(count - 1, x2))
            y1 = max(0, min(count - 1, y1))
            y2 = max(0, min(count - 1, y2))

            for ty in range(min(y1, y2), max(y1, y2) + 1):
                for tx in range(min(x1, x2), max(x1, x2) + 1):

                    left, bottom, right, top = get_tile_bounds(
                        zoom, tx, ty
                    )

                    tile_box = box(left, bottom, right, top)

                    # 扩边裁剪：线状要素避免接缝断线，面状要素避免描边
                    # 沿着瓦片边界画出一圈线。POI 是点，不需要扩边。
                    if feature_type in LINE_TYPES:
                        margin_px = TILE_LINE_CLIP_MARGIN_PX
                    elif feature_type == "poi":
                        margin_px = 0.0
                    else:
                        margin_px = TILE_AREA_CLIP_MARGIN_PX

                    if margin_px > 0:
                        scale = TILE_SIZE / (right - left)
                        margin = margin_px / scale
                        clip_box = box(left - margin, bottom - margin,
                                       right + margin, top + margin)
                    else:
                        clip_box = tile_box

                    clipped = clip_geometry(geom, clip_box, feature_type)

                    if clipped is None or clipped.is_empty:
                        continue

                    tiles[(zoom, tx, ty)].append(
                        (feature_type, clipped)
                    )

    return tiles


# 没有要素的瓦片是否补一张纯底色瓦片。
#
# 设备端在索引里查不到瓦片时会 lv_image_set_src(NULL)，那块 256x256 直接
# 露出画布底色（白色）。路网/建筑之间的空洞、岛上的空地需要补上底色，
# 但覆盖区域外再补一圈纯底色没有意义，地图边缘会多出一条米白色带，
# 所以这里只补被已有瓦片包围住的内部空洞，不向外扩。
FILL_INNER_TILES = True


def fill_inner_tiles(tiles):
    """给被已有瓦片包围住的空瓦片补一张纯底色瓦片，不向外扩。

    从覆盖区域的包围盒外框往里 flood fill，走不到的空瓦片就是内部空洞；
    包围盒外框本身在覆盖区域之外，所以外扩的那一圈不会被补上。
    """

    covered = defaultdict(set)

    for zoom, tx, ty in tiles:
        covered[zoom].add((tx, ty))

    added = 0

    for zoom, cells in covered.items():

        minx = min(c[0] for c in cells) - 1
        maxx = max(c[0] for c in cells) + 1
        miny = min(c[1] for c in cells) - 1
        maxy = max(c[1] for c in cells) + 1

        outside = set()
        stack = [(minx, miny)]

        while stack:
            tx, ty = stack.pop()

            if (tx, ty) in outside or (tx, ty) in cells:
                continue
            if not (minx <= tx <= maxx and miny <= ty <= maxy):
                continue

            outside.add((tx, ty))
            stack.append((tx + 1, ty))
            stack.append((tx - 1, ty))
            stack.append((tx, ty + 1))
            stack.append((tx, ty - 1))

        for ty in range(miny, maxy + 1):
            for tx in range(minx, maxx + 1):
                if (tx, ty) in cells or (tx, ty) in outside:
                    continue
                # tiles 是 defaultdict(list)，取一次就生成一张纯底色瓦片
                tiles[(zoom, tx, ty)]
                added += 1

    return added


# 海面：OSM 里没有"海"的封闭面，只有 natural=coastline 这条线，方向约定是
# 沿 way 前进方向左边是陆地、右边是水。判断一个点在不在海里用这个方向就够
# 了，但把整张瓦片换底色只对整片水域成立：海岸线穿过的瓦片里水和陆地各占
# 一部分，必须把水面的形状画出来，否则海岸线附近整块都是米白。
#
# 做法：把瓦片范围内的海岸线裁出来，和瓦片外框一起 polygonize 成本地的小
# 面片，再用方向判定挑出水面。图幅边界把海岸线裁开的问题在瓦片尺度上不
# 存在 —— 裁到瓦片边缘的线段端点一定落在外框上，外框本身是闭合的。
# 面片判定只看面片边界上的海岸线段（polygonize 直接复用输入线段），见
# region_is_water()。
#
# 没有海岸线穿过的瓦片（开阔海面、离岸的大桥/码头、内陆空地）不能靠相邻
# 瓦片漫延判定：漫延一旦进入内陆，就会顺着没有要素的空瓦片一路扩散，把
# 整座城市染蓝。这里改成整幅图一次性 polygonize 得到"哪块是海"的遮罩，
# 瓦片整个落在遮罩里才整片填色，见 generate_sea_layers()。
SEA_EDGE_EXTEND_PX = 2.0      # 线段两端越过外框的长度，避免浮点误差闭不上环
SEA_MIN_TILE_AREA_PX2 = 2.0   # 小于这个面积（瓦片像素平方）的碎角不画
SEA_FILL_MAX_ZOOM = MAX_ZOOM  # 纯海面瓦片（没有要素）最多补到哪一级
# 海岸线段端点取整到毫米后当匹配键，用来找出面片边界上哪些边是海岸线
COAST_EDGE_KEY_DIGITS = 3

# 海面遮罩：整个图幅（而不是单张瓦片）多边形化一次，得到完整的海面范围。
# 整片填色的判定要求瓦片整个落在遮罩内部，边界上留一点点内缩，宁可少填
# 也不要把陆地涂蓝。
SEA_MASK_INSET_PX = 0.5       # 判定时瓦片内缩的像素


class CoastlineIndex:
    """用海岸线线段回答"这个点在不在海里"。"""

    def __init__(self, coastlines):
        self.lines = [
            line for line in coastlines
            if not line.is_empty and line.length > 0.0
        ]
        self.tree = STRtree(self.lines) if self.lines else None

    def is_water(self, px, py):
        """点 (Mercator x, y) 是否在海岸线右侧（海面）。"""

        if self.tree is None:
            return False

        point = Point(px, py)
        nearest = self.tree.nearest(point)

        # shapely 1.x 的 nearest() 返回几何对象，2.x 返回索引
        if hasattr(nearest, "geom_type"):
            line = nearest
        else:
            line = self.lines[int(nearest)]

        length = line.length

        if length <= 0.0:
            return False

        dist = line.project(point)
        step = min(max(length * 1e-6, 0.05), length)
        dist0 = dist - step if dist > step else 0.0
        dist1 = dist + step if dist + step < length else length

        if dist1 - dist0 <= 0.0:
            return False

        start = line.interpolate(dist0)
        end = line.interpolate(dist1)
        foot = line.interpolate(dist)

        # 叉积 > 0 在前进方向左侧（陆地），< 0 在右侧（水）
        cross = ((end.x - start.x) * (point.y - foot.y)
                 - (end.y - start.y) * (point.x - foot.x))

        return cross < 0.0

    def bounds(self):
        """所有海岸线的包围盒 (minx, miny, maxx, maxy)。"""

        return (
            min(line.bounds[0] for line in self.lines),
            min(line.bounds[1] for line in self.lines),
            max(line.bounds[2] for line in self.lines),
            max(line.bounds[3] for line in self.lines),
        )

    def lines_near(self, geom):
        """与 geom 相交的海岸线。

        shapely 1.x 的 query() 返回几何对象，2.x 返回索引，两种都兼容。
        """

        found = self.tree.query(geom)

        if len(found) == 0:
            return []

        if hasattr(found[0], "geom_type"):
            return list(found)

        return [self.lines[int(i)] for i in found]


def iter_line_coords(geom):
    """展开 LineString / MultiLineString，逐条产出坐标列表。"""

    if geom is None or geom.is_empty:
        return

    if geom.geom_type in ("LineString", "LinearRing"):
        yield list(geom.coords)
    elif hasattr(geom, "geoms"):
        for part in geom.geoms:
            yield from iter_line_coords(part)


def extend_line_ends(coords, distance):
    """把折线两端沿端段方向各延长 distance（闭合环不延长）。"""

    coords = [tuple(c) for c in coords]

    if len(coords) < 2 or coords[0] == coords[-1]:
        return coords

    x0, y0 = coords[0]
    x1, y1 = coords[1]
    x2, y2 = coords[-1]
    x3, y3 = coords[-2]

    n0 = math.hypot(x0 - x1, y0 - y1)
    n1 = math.hypot(x2 - x3, y2 - y3)

    if n0 > 0.0:
        coords[0] = (
            x0 + (x0 - x1) / n0 * distance,
            y0 + (y0 - y1) / n0 * distance,
        )
    if n1 > 0.0:
        coords[-1] = (
            x2 + (x2 - x3) / n1 * distance,
            y2 + (y2 - y3) / n1 * distance,
        )

    return coords


def polygon_parts(geom):
    """展开出几何里所有有效的面，忽略线和点等退化部分。"""

    if geom is None or geom.is_empty:
        return []

    if geom.geom_type == "Polygon":
        return [geom] if geom.area > 0.0 else []

    parts = []

    for part in getattr(geom, "geoms", ()):
        parts.extend(polygon_parts(part))

    return parts


def _box_exit_point(x, y, bounds):
    """矩形内部一点沿最近的方向到边框上的位置。"""

    left, bottom, right, top = bounds

    candidates = (
        (x - left, (left, min(max(y, bottom), top))),
        (right - x, (right, min(max(y, bottom), top))),
        (y - bottom, (min(max(x, left), right), bottom)),
        (top - y, (min(max(x, left), right), top)),
    )

    return min(candidates, key=lambda item: item[0])[1]


def _coast_edge_key(a, b):
    """海岸线段 (a, b) 端点的匹配键（取整到毫米，消除浮点误差）。"""

    digits = COAST_EDGE_KEY_DIGITS
    return (round(a[0], digits), round(a[1], digits),
            round(b[0], digits), round(b[1], digits))


def _record_coast_edges(edges, coords):
    """把一条海岸线每一段的走向记进 edges（正反两个方向都记）。

    两个方向存的都是海岸线本身的走向。面片边界可能是同向、也可能是反向
    经过这段海岸线，region_is_water() 要用它来和边的实际走向做点积。
    """

    for a, b in zip(coords, coords[1:]):
        if a == b:
            continue
        direction = (b[0] - a[0], b[1] - a[1])
        edges[_coast_edge_key(a, b)] = direction
        edges[_coast_edge_key(b, a)] = direction


def region_is_water(poly, coast_edges, index):
    """判断 polygonize 出来的面片是不是海面。

    polygonize 直接复用输入线段，所以面片边界上贴着海岸线的那几条边，
    端点和 coast_edges 里记的对得上。对每条这样的边：面片内部在它的
    哪一侧，按"海岸线左边是陆地、右边是水"就能定出这块面片是水还是陆。

    不再用面片代表点判定 —— 代表点离海岸线可能很远，最近的海岸线也可能
    是另一块陆地的岸，左右会认错（澳门关闸一带的瓦片整块变蓝就是这样）。

    边界上一条海岸线段都对不上（整片由瓦片外框围成）时退回代表点判定。
    """

    water_votes = 0
    votes = 0

    rings = [(poly.exterior, True)]
    rings.extend((ring, False) for ring in poly.interiors)

    for ring, is_exterior in rings:
        # 外环逆时针、内环顺时针时，面片内部在 ring 前进方向的左边
        material_left = ring.is_ccw if is_exterior else not ring.is_ccw
        coords = list(ring.coords)

        for a, b in zip(coords, coords[1:]):
            coast_dir = coast_edges.get(_coast_edge_key(a, b))

            if coast_dir is None:
                continue

            dx, dy = b[0] - a[0], b[1] - a[1]
            forward = dx * coast_dir[0] + dy * coast_dir[1] > 0.0

            # 这条边和海岸线同向时，面片内部在哪侧就是哪侧；
            # 反向（相邻两块面片共用一条海岸线，走向相反）时要翻过来
            material_left_of_coast = (
                material_left if forward else not material_left
            )

            votes += 1
            if not material_left_of_coast:
                water_votes += 1

    if votes:
        return water_votes * 2 > votes

    anchor = poly.representative_point()
    return index.is_water(anchor.x, anchor.y)


def collect_water_polygons(index, clip_box, extend):
    """把 clip_box 范围内的海岸线闭合、多边形化，挑出水面面片。

    clip_box 可以是单张瓦片的外框，也可以是整幅图（算海面遮罩用）。
    返回 (水面面片列表, clip_box 里有没有海岸线)。面片已经被外框围住。
    """

    pieces = []
    coast_edges = {}
    bounds = clip_box.bounds

    for line in index.lines_near(clip_box):
        # 海岸线是线要素；feature_type 只影响裁剪失败时的修复分支
        clipped = clip_geometry(line, clip_box, "waterway")

        if clipped is None or clipped.is_empty:
            continue

        for coords in iter_line_coords(clipped):
            coords = [tuple(c) for c in coords]

            if len(coords) < 2:
                continue

            # 闭合的海岸线（岛屿）直接参与 polygonize
            if coords[0] == coords[-1]:
                _record_coast_edges(coast_edges, coords)
                pieces.append(LineString(coords))
                continue

            # 数据本身在瓦片内部断开的端点（图幅边界把海岸线裁断处）：
            # 补一条连到外框的直线，否则这一侧闭不上环，多边形化会失败。
            # 这条补线不是海岸线，不记进 coast_edges。
            for x, y in (coords[0], coords[-1]):
                if not clip_box.contains(Point(x, y)):
                    continue
                ex, ey = _box_exit_point(x, y, bounds)
                dx, dy = ex - x, ey - y
                norm = math.hypot(dx, dy)
                if norm > 0.0:
                    pieces.append(LineString([
                        (x, y),
                        (ex + dx / norm * extend, ey + dy / norm * extend),
                    ]))

            # 两端延长是共线的，走向不变，照常记入匹配表
            extended = extend_line_ends(coords, extend)
            _record_coast_edges(coast_edges, extended)
            pieces.append(LineString(extended))

    if not pieces:
        return [], False

    water = []

    try:
        linework = unary_union(pieces + [clip_box.exterior])

        for poly in polygonize(linework):
            if poly.geom_type != "Polygon" or poly.area <= 0.0:
                continue
            if region_is_water(poly, coast_edges, index):
                water.append(poly)

    except Exception:
        return [], True

    return water, True


def tile_water_geometry(index, clip_box, extend):
    """返回 (瓦片里的水面几何或 None, 瓦片里有没有海岸线)。

    有海岸线时几何是用 polygonize 裁出来的精确水面；没有海岸线和局部
    闭合失败时返回 None，整片海面由 generate_sea_layers() 的遮罩判定。
    """

    water, has_coastline = collect_water_polygons(index, clip_box, extend)

    if not water:
        return None, has_coastline

    clipped = []

    for poly in water:
        clipped.extend(polygon_parts(poly.intersection(clip_box)))

    if not clipped:
        return None, has_coastline

    if len(clipped) == 1:
        return clipped[0], has_coastline

    return MultiPolygon(clipped), has_coastline


def dataset_water_mask(index, clip_box, extend):
    """整幅图的海面遮罩（水面面片并集），没有海岸线时返回 None。"""

    water, _ = collect_water_polygons(index, clip_box, extend)

    if not water:
        return None

    return unary_union(water)


def prepare_mask(mask):
    """给包含判定加 R 树索引；旧版 shapely 没有 prepared 时退回原几何。"""

    if mask is None:
        return None

    try:
        from shapely.prepared import prep
        return prep(mask)
    except Exception:
        return mask


def tile_samples_water(index, left, bottom, right, top):
    """瓦片内 5 个采样点是否都在海里。

    整片海面遮罩是整幅图一次 polygonize 出来的，万一某处海岸线没闭严，
    水面会漏进内陆、遮罩把陆地也包进去。这里用最近海岸线的左右侧再
    交叉验证一遍：只要有一个采样点判定是陆地，就不整片填色。宁可少画
    一片海，也不要把城市涂蓝。
    """

    xs = (left + (right - left) * 0.25,
          (left + right) * 0.5,
          left + (right - left) * 0.75)
    ys = (bottom + (top - bottom) * 0.25,
          (bottom + top) * 0.5,
          bottom + (top - bottom) * 0.75)

    points = ((xs[1], ys[1]), (xs[0], ys[0]), (xs[2], ys[0]),
              (xs[0], ys[2]), (xs[2], ys[2]))

    return all(index.is_water(x, y) for x, y in points)


def generate_sea_layers(tiles, coastlines):
    """把海面按瓦片裁好，作为最底层的 "sea" 图层加进 tiles。

    返回 (新补的纯海面瓦片数, 带海面的瓦片数,
          海岸线局部闭合失败的瓦片 (zoom, x, y) 列表)。
    """

    index = CoastlineIndex(coastlines)

    if index.tree is None:
        return 0, 0, []

    minx, miny, maxx, maxy = index.bounds()

    # 海岸线在图幅边界处会被裁断，海面会延伸到端点之外，外扩一点覆盖住
    pad_x = (maxx - minx) * 0.02 + 1.0
    pad_y = (maxy - miny) * 0.02 + 1.0

    minx -= pad_x
    maxx += pad_x
    miny -= pad_y
    maxy += pad_y

    added = 0
    covered = 0
    fallback = []   # 局部闭合失败、改由海面遮罩判定的瓦片 (zoom, x, y)

    # 整幅图的海面遮罩: 海岸线一次性 polygonize 成完整的水面范围, 各缩放级
    # 共用。遮罩比瓦片范围再外扩一点, 最边上的瓦片也能做包含判定。
    mask_box = box(minx - pad_x, miny - pad_y, maxx + pad_x, maxy + pad_y)
    mask = dataset_water_mask(
        index, mask_box,
        SEA_EDGE_EXTEND_PX * (maxx - minx) / (TILE_SIZE * (1 << MAX_ZOOM)),
    )
    mask_ref = prepare_mask(mask)

    if mask is not None:
        mx0, my0, mx1, my1 = mask_box.bounds
        cover = mask.area / max(1e-9, (mx1 - mx0) * (my1 - my0))
        print(f"海面遮罩: 占图幅 {cover:.1%}"
              f"（{len(polygon_parts(mask))} 块）")

    for zoom in range(MIN_ZOOM, MAX_ZOOM + 1):

        x1, y1 = mercator_to_tile(minx, maxy, zoom)
        x2, y2 = mercator_to_tile(maxx, miny, zoom)

        tx_start, tx_end = min(x1, x2), max(x1, x2)
        ty_start, ty_end = min(y1, y2), max(y1, y2)

        for ty in range(ty_start, ty_end + 1):
            for tx in range(tx_start, tx_end + 1):

                key = (zoom, tx, ty)

                # 纯海面瓦片已经不再补了，这张瓦片又还不存在，直接跳过
                if zoom > SEA_FILL_MAX_ZOOM and key not in tiles:
                    continue

                left, bottom, right, top = get_tile_bounds(zoom, tx, ty)
                scale = TILE_SIZE / (right - left)
                margin = TILE_AREA_CLIP_MARGIN_PX / scale

                water = None

                # 整张瓦片落在海面遮罩内部才整片填色。遮罩是按海岸线真实
                # 几何算出来的, 内陆瓦片不在里面, 不会再整块被涂蓝。再用
                # 采样点交叉验证一次, 防止遮罩漏成一片时把陆地包进去。
                if mask_ref is not None:
                    inset = SEA_MASK_INSET_PX / scale
                    if (mask_ref.contains(box(left + inset, bottom + inset,
                                              right - inset, top - inset))
                            and tile_samples_water(index, left, bottom,
                                                   right, top)):
                        # 用带外扩的瓦片外框当水面, 相邻瓦片之间不留缝
                        water = box(left - margin, bottom - margin,
                                    right + margin, top + margin)

                if water is None:
                    water, has_coastline = tile_water_geometry(
                        index,
                        box(left - margin, bottom - margin,
                            right + margin, top + margin),
                        SEA_EDGE_EXTEND_PX / scale,
                    )
                    if has_coastline and water is None:
                        fallback.append(key)

                if water is None:
                    continue

                if water.area * scale * scale < SEA_MIN_TILE_AREA_PX2:
                    continue

                if key not in tiles:
                    tiles[key]      # defaultdict: 补一张只有海面的瓦片
                    added += 1

                tiles[key].append(("sea", water))
                covered += 1

    return added, covered, fallback


def clean_label_text(name):
    """规整标注文本，按 UTF-8 字符边界截断到 LABEL_MAX_NAME_BYTES。"""

    if not name:
        return None

    # OSM 里偶尔有换行/连续空格，设备端 label 是单行显示，先压成一个空格
    text = " ".join(name.split())

    if not text:
        return None

    raw = text.encode("utf-8")

    if len(raw) > LABEL_MAX_NAME_BYTES:
        # 直接切字节会把最后一个字符切成半个，decode(ignore) 丢掉残片
        raw = raw[:LABEL_MAX_NAME_BYTES]
        text = raw.decode("utf-8", "ignore")
        raw = text.encode("utf-8")

    if not raw:
        return None

    return raw


def mercator_to_world_u32(x, y):
    """Web Mercator 米制坐标归一化成 [0,1] 的 32 位定点数。"""

    wx = (x + WEB_MERCATOR_LIMIT) / WORLD_SIZE
    wy = (WEB_MERCATOR_LIMIT - y) / WORLD_SIZE

    wx = min(max(wx, 0.0), 1.0)
    wy = min(max(wy, 0.0), 1.0)

    return (
        int(wx * 4294967295.0),
        int(wy * 4294967295.0),
    )


def collect_labels(features):
    """挑出每个瓦片要显示的文本标注。

    返回 {(zoom, tx, ty): [(world_x, world_y, kind, utf8_text), ...]}。
    坐标是归一化的世界坐标，设备端按当前缩放换算成屏幕像素，所以同一份
    标注数据可以任意平移/旋转，不会被瓦片边界裁断。
    """

    labels = defaultdict(list)

    if not LABELS_ENABLED:
        return labels

    for feature_type, geom, tags in features:

        if geom.is_empty:
            continue

        if feature_type == "poi":
            # 只保留 place=* 节点（城市/区县/乡镇名）；商铺、餐馆、设施等
            # 普通 POI 不再标注，地图上只留地物和道路的名字。
            if not tags.get("place"):
                continue
            kind = LABEL_KIND_PLACE
        else:
            kind = LABEL_KIND_BY_TYPE.get(feature_type)

            if kind is None:
                continue

        text = clean_label_text(tags.get("name"))

        if text is None:
            continue

        # 地名从最低缩放级就开始标，其它图层放大后再出现；
        # 几何本身没出现的级别也不能有标注（例如 z15 的步道）。
        if kind == LABEL_KIND_PLACE:
            min_zoom = MIN_ZOOM
        else:
            min_zoom = max(LABEL_MIN_ZOOM.get(feature_type, MAX_ZOOM + 1),
                           feature_min_zoom(feature_type, tags))

        is_line = feature_type in LINE_TYPES

        for zoom in range(MIN_ZOOM, MAX_ZOOM + 1):

            if zoom < min_zoom:
                continue

            if is_line:
                add_line_labels(labels, zoom, geom, feature_type, kind, text)
                continue

            point = label_area_anchor(geom, feature_type, zoom)

            if point is None:
                continue

            tx, ty = mercator_to_tile(point.x, point.y, zoom)
            add_label(labels, zoom, tx, ty, point.x, point.y, kind, text)

    limit_labels(labels)

    return labels


def label_area_anchor(geom, feature_type, zoom):
    """点/面要素的标注锚点：只落在锚点所在的那一张瓦片里。"""

    if feature_type == "poi":
        return geom

    minx, miny, maxx, maxy = geom.bounds
    pixel_m = get_tile_pixel_size(zoom)

    if feature_type == "building":
        min_px = LABEL_MIN_BUILDING_PX
    else:
        min_px = LABEL_MIN_AREA_PX

    # 图上只有几十个像素的小水面/小绿地/小房子不标名
    if min(maxx - minx, maxy - miny) / pixel_m < min_px:
        return None

    # 大块面要素在整块图形的内部点标一次；不能按瓦片裁剪后的中心标，
    # 否则一个大湖会在它覆盖的每个瓦片里都出现一次
    try:
        return geom.representative_point()
    except Exception:
        return None


def add_line_labels(labels, zoom, geom, feature_type, kind, text):
    """线状要素逐瓦片放标注：取瓦片内可见段的中点，长路名会沿路重复。"""

    minx, miny, maxx, maxy = geom.bounds

    x1, y1 = mercator_to_tile(minx, maxy, zoom)
    x2, y2 = mercator_to_tile(maxx, miny, zoom)

    for ty in range(min(y1, y2), max(y1, y2) + 1):
        for tx in range(min(x1, x2), max(x1, x2) + 1):

            left, bottom, right, top = get_tile_bounds(zoom, tx, ty)

            tile_box = box(left, bottom, right, top)

            part = clip_geometry(geom, tile_box, feature_type)

            if part is None or part.is_empty:
                continue

            scale = TILE_SIZE / (right - left)

            if part.length * scale < LABEL_MIN_LINE_PX:
                continue

            point = part.interpolate(0.5, normalized=True)

            add_label(labels, zoom, tx, ty, point.x, point.y, kind, text)


def add_label(labels, zoom, tx, ty, x, y, kind, text):
    """坐标转定点数后追加一条标注。"""

    world_x, world_y = mercator_to_world_u32(x, y)

    labels[(zoom, tx, ty)].append(
        (world_x, world_y, kind, text)
    )


def limit_labels(labels):
    """每个瓦片按优先级去重并截到 LABEL_MAX_PER_TILE 条。

    同一条路在 OSM 里常被拆成多个 Way，同一瓦片里会出现好几个同名标注，
    按文本去重后只留一条。
    """

    for key, records in labels.items():

        seen = set()
        kept = []

        # kind 小的优先（地名 > 主干道 > 水/绿 > POI > 次干道）
        for record in sorted(records, key=lambda item: item[2]):

            text = record[3]

            if text in seen:
                continue

            seen.add(text)
            kept.append(record)

            if len(kept) >= LABEL_MAX_PER_TILE:
                break

        labels[key] = kept


SIMPLIFY_GEOMETRY_TYPES = (
    "LineString",
    "LinearRing",
    "Polygon",
    "MultiLineString",
    "MultiPolygon",
)


# ============================================================
# "简化模式"（设备端 B 按钮按下，默认开启）保留的图层
# ============================================================
# 只保留海面、水体（河/湖/水库的面和线）、铁路和道路；绿地、地块/商业/
# 工业/沙滩/码头/建筑/POI 在设备端直接跳过字节流，不进入 SVG 解析器，
# 用来提高帧率。
# 转换时按图层顺序把这些保留图层合并成连续区间，连同文档首尾一起写进
# 根元素的 mk<idx>-off / mk<idx>-len 属性，见 render_tile()。
SIMPLE_MODE_KEEP_LAYERS = frozenset({
    "sea",
    "water", "waterway",
    "railway",
    "road_minor", "road_major",
})
# 设备端一次最多读几段简化区间（海 / 水体 / 铁路 / 道路，加上文档开头
# 的根元素和结尾的 </svg>，最多 5 段）。这个数必须和
# map_vector.c 里的 MAP_VECTOR_SIMPLE_RANGES 一致，超出的区间设备端读不到。
SIMPLE_MODE_MAX_RANGES = 5
SIMPLE_MODE_SVG_CLOSE = "</svg>"


def render_tile(tile_features, zoom, x, y, options):
    """按指定的细节等级生成一张瓦片的 SVG 字节。

    options = (build_scale, road_scale, dropped)：
      build_scale 建筑简化倍数，road_scale 道路简化倍数（道路始终保留），
      dropped 是要整层丢弃的图层（只有 POI / 建筑会出现在这里）。
    """

    build_scale, road_scale, dropped = options

    left, bottom, right, top = get_tile_bounds(
        zoom, x, y
    )

    scale = TILE_SIZE / (right - left)
    pixel = get_tile_pixel_size(zoom)
    width_scale = WIDTH_SCALE_BY_ZOOM.get(zoom, 1.0)
    road_width = ROAD_WIDTH_BY_ZOOM.get(zoom, {})

    elements = []

    # 根元素上带 mk<idx>-off / mk<idx>-len 属性对，标出"简化模式"保留的
    # 图层（海/水体/铁路/道路）在本文档里的字节区间。设备端只读这些区间，
    # 其余图层的字节直接跳过，不用解析 SVG（见 map_vector.c 的
    # map_vector_load_spans）。数字补零到固定宽度，这样根元素长度与数值
    # 无关，可以先算偏移再格式化。
    mask_placeholder = " ".join(
        f'mk{i}-off="0000000" mk{i}-len="0000000"'
        for i in range(SIMPLE_MODE_MAX_RANGES)
    )
    root_svg = (
        f'<svg xmlns="http://www.w3.org/2000/svg" '
        f'width="{TILE_SIZE}" height="{TILE_SIZE}" '
        f'viewBox="0 0 {TILE_SIZE} {TILE_SIZE}" '
        f'{mask_placeholder}>'
    )

    # 底色不再写进每张瓦片：设备端把地图容器的背景设成 BASE_FILL 一次填满
    # （map_tiles.c 的 MAP_BASE_FILL_COLOR），省掉每帧每块瓦片一个 256x256
    # 的矩形填充。改 BASE_FILL 时两边要一起改。
    prefix_len = len(root_svg)
    body_len = 0
    layer_spans = []    # (图层名, body 内偏移, 字节数)

    # 图层顺序（从下到上）：海面 → 地块 → 绿地 → 水域 → 线状设施 →
    # 建筑 → 道路 → POI
    layer_order = [
        "sea",
        "land",
        "commercial",
        "industrial",
        "sand",
        "green",
        "green_park",
        "green_pitch",
        "water",
        "waterway",
        "pier",
        "railway",
        "building",
        "road_minor",
        "road_major",
        "poi",
    ]

    if not POI_MARKERS_ENABLED:
        layer_order.remove("poi")

    for layer in layer_order:

        if layer in dropped:
            continue

        # 建筑按缩放级别和降级档位单独简化；道路在最后一级降级时才放宽。
        if layer == "building":
            tolerance = pixel * BUILDING_SIMPLIFY_PIXELS.get(zoom, 0.6) * build_scale
        elif layer in ("road_major", "road_minor"):
            tolerance = pixel * SIMPLIFY_PIXELS[layer] * road_scale
        else:
            # POI 是点要素，不参与简化，没有配置时容差为 0。
            tolerance = pixel * SIMPLIFY_PIXELS.get(layer, 0.0)

        min_building_area = (
            MIN_BUILDING_AREA_PX2.get(zoom, 0.0)
            if layer == "building" else 0.0
        )

        layer_geoms = []

        for feature_type, geom in tile_features:
            if feature_type != layer:
                continue

            # 简化在裁剪后进行，容差按当前缩放级别的像素换算，
            # 这样低缩放级别的瓦片不会因为顶点过多而膨胀。
            if tolerance > 0 and geom.geom_type in SIMPLIFY_GEOMETRY_TYPES:
                simplified = geom.simplify(
                    tolerance, preserve_topology=True
                )
                if simplified.is_empty:
                    # 道路即使简化成空也不能丢，退回原始几何
                    if layer not in ("road_major", "road_minor"):
                        continue
                else:
                    geom = simplified

            # 低缩放级别下丢掉只有一两个像素的小建筑
            if (min_building_area > 0
                    and geom.area * scale * scale < min_building_area):
                continue

            layer_geoms.append(geom)

        layer_elements = layer_to_svg(
            layer_geoms, layer, left, top, scale, width_scale,
            width_override=road_width.get(layer),
        )
        layer_len = sum(len(e) for e in layer_elements)
        layer_off = body_len

        elements.extend(layer_elements)
        body_len += layer_len
        layer_spans.append((layer, layer_off, layer_len))

    # 合并相邻的保留图层，并换算成文档绝对偏移。
    # 第一个区间固定从 0 开始（<svg> 根元素），最后一个区间补上文档结尾的
    # </svg>，这样设备端只读保留区间也能得到完整文档。
    keep_ranges = [(0, prefix_len)]
    for layer, off, length in layer_spans:
        if length == 0 or layer not in SIMPLE_MODE_KEEP_LAYERS:
            continue
        start = prefix_len + off
        if keep_ranges and keep_ranges[-1][0] + keep_ranges[-1][1] == start:
            keep_ranges[-1] = (
                keep_ranges[-1][0], keep_ranges[-1][1] + length
            )
        else:
            keep_ranges.append((start, length))

    close_start = prefix_len + body_len
    if keep_ranges[-1][0] + keep_ranges[-1][1] == close_start:
        keep_ranges[-1] = (
            keep_ranges[-1][0],
            keep_ranges[-1][1] + len(SIMPLE_MODE_SVG_CLOSE),
        )
    else:
        keep_ranges.append((close_start, len(SIMPLE_MODE_SVG_CLOSE)))

    if len(keep_ranges) > SIMPLE_MODE_MAX_RANGES:
        raise RuntimeError(
            "简化模式保留图层被拆成 %d 段, 超过 SIMPLE_MODE_MAX_RANGES=%d"
            % (len(keep_ranges), SIMPLE_MODE_MAX_RANGES)
        )

    mask_attrs = []
    for i in range(SIMPLE_MODE_MAX_RANGES):
        off, length = keep_ranges[i] if i < len(keep_ranges) else (0, 0)
        mask_attrs.append(f'mk{i}-off="{off:07d}" mk{i}-len="{length:07d}"')

    svg = (
        root_svg.replace(mask_placeholder, " ".join(mask_attrs))
        + "".join(elements)
        + SIMPLE_MODE_SVG_CLOSE
    )

    return svg.encode("utf-8")


def build_svg(tile_features, zoom, x, y):
    """将一张瓦片的要素生成 SVG 字节。

    超限时按下面的顺序降级，道路只会被进一步简化，永远不会整层丢弃。
    返回 (svg 字节, 实际丢弃的图层元组)。
    """

    plans = [
        (1.0, 1.0, ()),                    # 基准
        (2.0, 1.0, ()),                    # 建筑加倍简化
        (4.0, 1.0, ()),
        (4.0, 1.0, ("poi",)),              # 再丢 POI
        (6.0, 1.0, ("poi",)),
        (1.0, 1.0, ("building", "poi")),   # 再丢建筑
        (1.0, 2.0, ("building", "poi")),   # 道路放宽简化，仍保留
        (1.0, 4.0, ("building", "poi")),
        (1.0, 8.0, ("building", "poi")),
    ]

    data = b""
    dropped = ()

    for build_scale, road_scale, plan_dropped in plans:
        data = render_tile(
            tile_features, zoom, x, y,
            (build_scale, road_scale, plan_dropped)
        )
        dropped = plan_dropped

        if len(data) <= MAX_TILE_BYTES:
            break

    return data, dropped


# ============================================================
# BIN 打包
# ============================================================

# 生成后自检：统计瓦片内部"悬空"的主干道端点，即上下左右都不连着另一条
# 主干道、又不在瓦片边界(裁剪处)上的端点。这种位置就是道路看起来断开的地方。
CHECK_ROAD_ENDS = True


def line_endpoints(geom):
    """返回几何对象里每条线的两个端点。"""

    if geom.geom_type in ("LineString", "LinearRing"):
        coords = list(geom.coords)
        return [coords[0], coords[-1]] if len(coords) >= 2 else []

    if geom.geom_type.startswith("Multi") or geom.geom_type == "GeometryCollection":
        result = []
        for part in geom.geoms:
            result.extend(line_endpoints(part))
        return result

    return []


def check_road_ends(tiles, layer="road_major", max_report=20):
    """打印瓦片内部的主干道悬空端点，用来定位道路断开的位置。

    注意：主干道转成次干道(白色)的路口也会被统计进来，如果断口处
    实际上是白色细线，说明问题在分类/配色而不是几何。
    """

    per_zoom = defaultdict(int)
    samples = []

    for (zoom, tx, ty), features in sorted(tiles.items()):

        left, bottom, right, top = get_tile_bounds(zoom, tx, ty)
        scale = TILE_SIZE / (right - left)
        cell = 2.0  # 端点合并到 2px 网格，抵消坐标取整误差

        buckets = defaultdict(int)

        for feature_type, geom in features:
            if feature_type != layer:
                continue
            for x, y in line_endpoints(geom):
                px = (x - left) * scale
                py = (top - y) * scale
                buckets[(round(px / cell), round(py / cell))] += 1

        border = TILE_LINE_CLIP_MARGIN_PX + 1.0

        for (bx, by), count in buckets.items():
            if count > 1:
                continue
            px = bx * cell
            py = by * cell
            if (px <= border or py <= border
                    or px >= TILE_SIZE - border
                    or py >= TILE_SIZE - border):
                continue
            per_zoom[zoom] += 1
            if len(samples) < max_report:
                samples.append((zoom, tx, ty, px, py))

    if not per_zoom:
        print("主干道端点自检：未发现瓦片内部的悬空端点")
        return

    print("主干道端点自检：瓦片内部有悬空端点，道路可能在这里断开")
    for zoom in sorted(per_zoom):
        print(f"  z{zoom}: {per_zoom[zoom]} 处")
    print("  示例（zoom, tile_x, tile_y, 瓦片内像素 x/y）：")
    for zoom, tx, ty, px, py in samples:
        print(f"    z{zoom} {tx}/{ty} @ ({px:.0f}, {py:.0f})")


def pack_label_section(labels):
    """把标注打包成 (节头, 瓦片索引, 数据区) 三段。"""

    blob = bytearray()
    entries = []

    for key in sorted(labels):

        records = labels[key]

        if not records:
            continue

        start = len(blob)

        for world_x, world_y, kind, text in records:
            blob += struct.pack(
                LABEL_RECORD_FORMAT,
                world_x, world_y, kind, len(text)
            )
            blob += text

        entries.append(
            (key[0], key[1], key[2], start, len(blob) - start)
        )

    if not entries:
        return b"", b"", b""

    data_rel = struct.calcsize(LABEL_SECTION_HEADER_FORMAT) + \
        len(entries) * struct.calcsize(LABEL_TILE_FORMAT)

    section_header = struct.pack(
        LABEL_SECTION_HEADER_FORMAT, len(entries), data_rel
    )

    index = bytearray()

    for zoom, x, y, offset, size in entries:
        index += struct.pack(
            LABEL_TILE_FORMAT, zoom, x, y, offset, size
        )

    return section_header, bytes(index), bytes(blob)


def write_bin(tiles, labels, output_path):

    sorted_tiles = sorted(
        tiles.items(),
        key=lambda item: item[0]
    )

    header_size = struct.calcsize(HEADER_FORMAT)
    index_size = struct.calcsize(INDEX_FORMAT)

    tile_count = len(sorted_tiles)

    index_offset = header_size
    data_offset = header_size + tile_count * index_size

    index_records = []
    current_offset = data_offset
    max_size = 0
    capped_count = 0
    zoom_max = {}
    oversized = []
    dropped_stats = defaultdict(
        lambda: {"tiles": 0, "building": 0, "poi": 0}
    )

    print(f"开始写入 BIN，共 {tile_count} 张瓦片")

    with open(output_path, "wb+") as f:

        # 先预留文件头和索引表
        f.write(b"\x00" * data_offset)

        # 连续写入 SVG 数据区
        for i, (key, tile_features) in enumerate(sorted_tiles):

            zoom, x, y = key

            svg_data, dropped = build_svg(
                tile_features, zoom, x, y
            )

            size = len(svg_data)

            if dropped:
                stats = dropped_stats[zoom]
                stats["tiles"] += 1
                if "building" in dropped:
                    stats["building"] += 1
                if "poi" in dropped:
                    stats["poi"] += 1

            if size > max_size:
                max_size = size

            if size > zoom_max.get(zoom, 0):
                zoom_max[zoom] = size

            if size > MAX_TILE_BYTES:
                capped_count += 1
                oversized.append((size, zoom, x, y))

            f.write(svg_data)

            index_records.append(
                (zoom, x, y, current_offset, size)
            )

            current_offset += size

            if (i + 1) % 500 == 0:
                print(
                    f"  已写入 {i + 1}/{tile_count} 张"
                )

        # 标注节紧跟在瓦片数据后面，文件头里记下它的绝对偏移
        label_header, label_index, label_blob = pack_label_section(labels)
        label_section_offset = 0

        if label_header:
            label_section_offset = current_offset
            f.write(label_header)
            f.write(label_index)
            f.write(label_blob)

        # 回到文件头
        f.seek(0)

        header = struct.pack(
            HEADER_FORMAT,
            MAGIC,
            VERSION,
            TILE_SIZE,
            MIN_ZOOM,
            MAX_ZOOM,
            tile_count,
            label_section_offset,
            index_offset,
            data_offset
        )

        f.write(header)

        # 写入索引表
        f.seek(index_offset)

        for zoom, x, y, offset, size in index_records:
            f.write(
                struct.pack(
                    INDEX_FORMAT,
                    zoom,
                    x,
                    y,
                    offset,
                    size
                )
            )

    print("BIN 写入完成")
    print(f"最大瓦片：{max_size / 1024:.1f} KB")

    if label_section_offset:
        label_count = sum(len(records) for records in labels.values())
        label_bytes = (len(label_header) + len(label_index)
                       + len(label_blob))
        print(f"文字标注：{label_count} 条 / {len(label_index) // 16} 张瓦片，"
              f"共 {label_bytes / 1024:.1f} KB")
    else:
        print("文字标注：无")

    for zoom in sorted(zoom_max):
        print(f"  z{zoom} 最大瓦片：{zoom_max[zoom] / 1024:.1f} KB")

    if dropped_stats:
        print("超限降级的瓦片（道路始终保留）：")
        for zoom in sorted(dropped_stats):
            stats = dropped_stats[zoom]
            print(
                f"  z{zoom}: {stats['tiles']} 张, "
                f"丢建筑 {stats['building']} 张, "
                f"丢 POI {stats['poi']} 张"
            )

    if capped_count:
        print(
            f"降级后仍超过 {MAX_TILE_BYTES // 1024} KB 的瓦片："
            f"{capped_count} 张（只剩道路和面要素，道路保留）"
        )

        oversized.sort(reverse=True)

        for size, zoom, x, y in oversized[:10]:
            print(f"  z{zoom}/{x}/{y}: {size / 1024:.1f} KB")


# ============================================================
# 主程序
# ============================================================

def main():

    start_time = time.time()

    if not os.path.exists(INPUT_PBF):
        print("错误：找不到输入文件：", INPUT_PBF)
        return

    print("====================================")
    print(" OSM PBF -> XYZ SVG -> BIN")
    print("====================================")

    print("输入文件：", INPUT_PBF)
    print("输出文件：", OUTPUT_BIN)
    print(f"缩放级别：{MIN_ZOOM} - {MAX_ZOOM}")
    print(f"瓦片大小：{TILE_SIZE} x {TILE_SIZE}")

    print("\n[1/3] 读取 OSM PBF...")

    handler = OSMHandler()

    # locations=True：
    # 建立 Node ID 到经纬度的位置索引，
    # 使 Way 的 node.location 可以正常读取。
    handler.apply_file(
        INPUT_PBF,
        locations=True,
        idx="flex_mem"
    )

    print("OSM 要素读取完成")
    print("要素统计：")

    for name, count in handler.counts.items():
        print(f"  {name}: {count}")

    print("Area 回调统计：", dict(handler.area_stats))
    print(f"其中 relation 组装出的面要素：{len(handler.relation_areas)} 个")

    relation_type_counts = defaultdict(int)

    for area_id, feature_type, tags in handler.relation_areas:
        relation_type_counts[feature_type] += 1

    print("  ", dict(relation_type_counts))

    for area_id, feature_type, tags in handler.relation_areas[:10]:
        print(f"  area {area_id} -> {feature_type}  {tags}")

    if handler.skipped_areas:
        print(f"被跳过的 relation area：{len(handler.skipped_areas)} 个")

        for area_id, tags, reason in handler.skipped_areas[:10]:
            print(f"  area {area_id} {tags}：{reason}")

    print("总要素数：", len(handler.features))

    if ASSEMBLE_RELATION_AREAS:
        added = assemble_relation_areas(handler, INPUT_PBF)

        if added:
            print(f"自行组装 multipolygon 补充面要素：{sum(added.values())} 个")

            for name, count in sorted(added.items()):
                print(f"  {name}: {count}")

            print("总要素数（含 relation 面）：", len(handler.features))

    welded, missed = weld_road_ends(handler.features)

    if ROAD_WELD_METERS > 0:
        print(f"主干道断口修补：缝合 {welded} 处"
              f"（半径 {ROAD_WELD_METERS:.0f} m）")
        print(f"  仍有 {missed} 个主干道端点半径内没有其他主干道，"
              f"多为路网尽头/图幅边界，属正常")

    print("\n[2/3] 生成 XYZ SVG 瓦片...")

    tiles = generate_tiles(handler.features)

    sea_added, sea_tiles, sea_fallback = generate_sea_layers(
        tiles, handler.coastlines
    )

    if sea_tiles:
        print(f"海面图层：{sea_tiles} 张瓦片"
              f"（其中新补 {sea_added} 张纯海面瓦片）")
        if sea_fallback:
            fallback_by_zoom = defaultdict(int)
            for fallback_zoom, _, _ in sea_fallback:
                fallback_by_zoom[fallback_zoom] += 1
            print(f"  海岸线局部闭合失败的瓦片：{len(sea_fallback)} 张"
                  f"（改由海面遮罩判定；{'，'.join(f'z{z}: {fallback_by_zoom[z]}' for z in sorted(fallback_by_zoom))}）")
            for fallback_zoom, tx, ty in sea_fallback[:10]:
                print(f"    z{fallback_zoom} {tx}/{ty}")
    elif not handler.coastlines:
        print("海面图层：无（数据里没有 natural=coastline）")

    if FILL_INNER_TILES:
        inner_added = fill_inner_tiles(tiles)
        print(f"补内部空洞瓦片：{inner_added} 张（不向外扩）")

    print("瓦片生成完成")
    print("瓦片总数：", len(tiles))

    print("\n[2.5/3] 提取文字标注...")

    labels = collect_labels(handler.features)

    # 只保留真正有瓦片的位置（要素在最低缩放级别以下不会生成瓦片）
    labels = {
        key: records for key, records in labels.items() if key in tiles
    }

    label_total = sum(len(records) for records in labels.values())

    print(f"标注总数：{label_total} 条，覆盖 {len(labels)} 张瓦片")

    if CHECK_ROAD_ENDS:
        check_road_ends(tiles)

    print("\n[3/3] 打包 BIN...")

    write_bin(tiles, labels, OUTPUT_BIN)

    elapsed = time.time() - start_time
    file_size = os.path.getsize(OUTPUT_BIN)

    print("\n====================================")
    print("处理完成")
    print("====================================")
    print("输出文件：", OUTPUT_BIN)
    print(f"文件大小：{file_size / 1024 / 1024:.2f} MB")
    print("瓦片数量：", len(tiles))
    print(f"总耗时：{elapsed:.2f} 秒")


if __name__ == "__main__":
    main()
