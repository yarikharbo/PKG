#include "DemoScenes.h"

#include "RasterEngine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace scenes {
namespace {

constexpr double kPi = 3.14159265358979323846;

SceneLayer& addLayer(Scene& scene, std::uint32_t color) {
    scene.layers.emplace_back(scene.width, scene.height, color);
    return scene.layers.back();
}

void line(VirtualGrid& grid, int x0, int y0, int x1, int y1) {
    raster::RasterEngine::bresenhamLine(x0, y0, x1, y1, grid);
}

void wuLine(VirtualGrid& grid, int x0, int y0, int x1, int y1) {
    raster::RasterEngine::wuLine(x0, y0, x1, y1, grid);
}

void circle(VirtualGrid& grid, int cx, int cy, int radius) {
    raster::RasterEngine::bresenhamCircle(cx, cy, radius, grid);
}

void fillTriangle(VirtualGrid& grid, int x0, int y0, int x1, int y1, int x2, int y2) {
    const int minY = std::min({y0, y1, y2});
    const int maxY = std::max({y0, y1, y2});
    double xs[4];
    for (int y = minY; y <= maxY; ++y) {
        int n = 0;
        auto edge = [&](int ax, int ay, int bx, int by) {
            if ((ay <= y && by > y) || (by <= y && ay > y)) {
                const double t = static_cast<double>(y - ay) / static_cast<double>(by - ay);
                xs[n++] = ax + t * (bx - ax);
            } else if (ay == y && by == y) {
                xs[n++] = ax;
                xs[n++] = bx;
            }
        };
        edge(x0, y0, x1, y1);
        edge(x1, y1, x2, y2);
        edge(x2, y2, x0, y0);
        if (n >= 2) {
            const double lo = *std::min_element(xs, xs + n);
            const double hi = *std::max_element(xs, xs + n);
            grid.fillRect(static_cast<int>(std::ceil(lo)), y,
                          static_cast<int>(std::floor(hi)), y, 1.0);
        }
    }
}

void fillPolygon(VirtualGrid& grid, const std::vector<std::pair<int, int>>& points) {
    if (points.size() < 3) return;
    int minY = points[0].second;
    int maxY = points[0].second;
    for (const auto& p : points) {
        minY = std::min(minY, p.second);
        maxY = std::max(maxY, p.second);
    }
    for (int y = minY; y <= maxY; ++y) {
        double lo = 1e9;
        double hi = -1e9;
        for (size_t i = 0; i < points.size(); ++i) {
            const auto& a = points[i];
            const auto& b = points[(i + 1) % points.size()];
            if ((a.second <= y && b.second > y) || (b.second <= y && a.second > y)) {
                const double t = static_cast<double>(y - a.second) /
                                 static_cast<double>(b.second - a.second);
                const double x = a.first + t * (b.first - a.first);
                lo = std::min(lo, x);
                hi = std::max(hi, x);
            }
        }
        if (hi >= lo) {
            grid.fillRect(static_cast<int>(std::ceil(lo)), y,
                          static_cast<int>(std::floor(hi)), y, 1.0);
        }
    }
}

void sunRays(VirtualGrid& grid, int cx, int cy, int inner, int outer, int count,
             bool alternate = true) {
    for (int i = 0; i < count; ++i) {
        const double angle = 2.0 * kPi * i / count;
        const int length = (alternate && (i % 2 == 1)) ? (outer - inner) * 2 / 3 : outer - inner;
        const int x0 = cx + static_cast<int>(std::lround(inner * std::cos(angle)));
        const int y0 = cy + static_cast<int>(std::lround(inner * std::sin(angle)));
        const int x1 = cx + static_cast<int>(std::lround((inner + length) * std::cos(angle)));
        const int y1 = cy + static_cast<int>(std::lround((inner + length) * std::sin(angle)));
        line(grid, x0, y0, x1, y1);
    }
}

void cloud(VirtualGrid& grid, int cx, int cy, int scale) {
    grid.fillCircle(cx, cy, scale);
    grid.fillCircle(cx - scale, cy - scale / 3, scale * 3 / 4);
    grid.fillCircle(cx + scale, cy - scale / 3, scale * 4 / 5);
    grid.fillCircle(cx + scale / 2, cy + scale / 2, scale * 2 / 3);
}

Scene makeHouse() {
    Scene scene;
    scene.id = "house";
    scene.title = "Домик (цветная сцена)";
    scene.backgroundTop = 0xFF8FD3FF;
    scene.backgroundBottom = 0xFFE9F8FF;

    // Трава.
    SceneLayer& grass = addLayer(scene, 0xFF66BB6A);
    grass.grid.fillRect(-160, -120, 160, -78);

    // Стена дома.
    SceneLayer& wall = addLayer(scene, 0xFFFFE0B2);
    wall.grid.fillRect(-62, -78, 62, 28);

    // Крыша: заливаем треугольник построчно.
    SceneLayer& roof = addLayer(scene, 0xFFD84315);
    fillTriangle(roof.grid, -78, 26, 0, 88, 78, 26);
    fillTriangle(roof.grid, -62, 28, 62, 28, 0, 82);

    // Труба.
    SceneLayer& chimney = addLayer(scene, 0xFF8D6E63);
    chimney.grid.fillRect(34, 58, 48, 88);
    chimney.grid.fillRect(31, 84, 51, 90);

    // Дверь.
    SceneLayer& door = addLayer(scene, 0xFF6D4C41);
    door.grid.fillRect(-14, -78, 14, -18);
    circle(door.grid, -2, -48, 2);

    // Окна.
    SceneLayer& window = addLayer(scene, 0xFF64B5F6);
    window.grid.fillRect(-52, -34, -26, -4);
    window.grid.fillRect(26, -34, 52, -4);
    window.grid.fillRect(-52, -34, -26, -4);
    line(window.grid, -39, -34, -39, -4);
    line(window.grid, -52, -19, -26, -19);
    line(window.grid, 39, -34, 39, -4);
    line(window.grid, 26, -19, 52, -19);

    // Контуры, чтобы картинка читалась.
    SceneLayer& ink = addLayer(scene, 0xFF4E342E);
    line(ink.grid, -62, -78, 62, -78);
    line(ink.grid, -62, -78, -62, 28);
    line(ink.grid, 62, -78, 62, 28);
    line(ink.grid, -78, 26, 0, 88);
    line(ink.grid, 0, 88, 78, 26);
    line(ink.grid, -62, 28, 62, 28);
    line(ink.grid, -14, -78, -14, -18);
    line(ink.grid, 14, -78, 14, -18);
    line(ink.grid, -14, -18, 14, -18);
    line(ink.grid, -62, -78, -78, 26);
    line(ink.grid, 62, -78, 78, 26);
    circle(ink.grid, -2, -48, 2);

    // Солнце и лучи.
    SceneLayer& sun = addLayer(scene, 0xFFFFD23F);
    sun.grid.fillCircle(-112, 78, 24);
    SceneLayer& rays = addLayer(scene, 0xFFFF9F1C);
    sunRays(rays.grid, -112, 78, 28, 48, 16);

    // Облака.
    SceneLayer& clouds = addLayer(scene, 0xFFFFFFFF);
    cloud(clouds.grid, 82, 78, 13);
    cloud(clouds.grid, 122, 96, 10);
    cloud(clouds.grid, 52, 100, 8);

    // Кустики и травинки.
    SceneLayer& bush = addLayer(scene, 0xFF2E7D32);
    bush.grid.fillCircle(-120, -72, 13);
    bush.grid.fillCircle(-104, -70, 10);
    bush.grid.fillCircle(118, -70, 11);
    bush.grid.fillCircle(132, -73, 9);
    for (int x = -150; x <= 150; x += 17) {
        line(bush.grid, x, -96, x + 3, -84);
        line(bush.grid, x + 3, -84, x + 7, -94);
    }

    return scene;
}

Scene makeClock() {
    Scene scene;
    scene.id = "clock";
    scene.title = "Часы (цветная сцена)";
    scene.backgroundTop = 0xFF17252E;
    scene.backgroundBottom = 0xFF37545F;

    SceneLayer& rim = addLayer(scene, 0xFF5D4037);
    rim.grid.fillCircle(0, 0, 92);
    SceneLayer& face = addLayer(scene, 0xFFFFF3E0);
    face.grid.fillCircle(0, 0, 82);
    SceneLayer& gold = addLayer(scene, 0xFFFFB300);
    circle(gold.grid, 0, 0, 92);
    circle(gold.grid, 0, 0, 83);

    SceneLayer& dark = addLayer(scene, 0xFF3E2723);
    for (int i = 0; i < 12; ++i) {
        const double angle = kPi / 2.0 - 2.0 * kPi * i / 12.0;
        const int x0 = static_cast<int>(std::lround(70 * std::cos(angle)));
        const int y0 = static_cast<int>(std::lround(70 * std::sin(angle)));
        const int x1 = static_cast<int>(std::lround(78 * std::cos(angle)));
        const int y1 = static_cast<int>(std::lround(78 * std::sin(angle)));
        line(dark.grid, x0, y0, x1, y1);
    }
    for (int i = 0; i < 60; ++i) {
        if (i % 5 == 0) continue;
        const double angle = kPi / 2.0 - 2.0 * kPi * i / 60.0;
        const int x0 = static_cast<int>(std::lround(75 * std::cos(angle)));
        const int y0 = static_cast<int>(std::lround(75 * std::sin(angle)));
        const int x1 = static_cast<int>(std::lround(78 * std::cos(angle)));
        const int y1 = static_cast<int>(std::lround(78 * std::sin(angle)));
        line(dark.grid, x0, y0, x1, y1);
    }

    // Время 10:10:30.
    SceneLayer& hourHand = addLayer(scene, 0xFF212121);
    const double hourAngle = kPi / 2.0 - 2.0 * kPi * (10.0 + 10.0 / 60.0) / 12.0;
    line(hourHand.grid, 0, 0,
         static_cast<int>(std::lround(42 * std::cos(hourAngle))),
         static_cast<int>(std::lround(42 * std::sin(hourAngle))));

    SceneLayer& minuteHand = addLayer(scene, 0xFF212121);
    const double minuteAngle = kPi / 2.0 - 2.0 * kPi * 10.0 / 60.0;
    line(minuteHand.grid, 0, 0,
         static_cast<int>(std::lround(62 * std::cos(minuteAngle))),
         static_cast<int>(std::lround(62 * std::sin(minuteAngle))));

    SceneLayer& secondHand = addLayer(scene, 0xFFE53935);
    const double secondAngle = kPi / 2.0 - 2.0 * kPi * 30.0 / 60.0;
    line(secondHand.grid, 0, 0,
         static_cast<int>(std::lround(66 * std::cos(secondAngle))),
         static_cast<int>(std::lround(66 * std::sin(secondAngle))));

    SceneLayer& center = addLayer(scene, 0xFF000000);
    center.grid.fillCircle(0, 0, 6);

    // Подставка и маятник.
    SceneLayer& stand = addLayer(scene, 0xFF8D6E63);
    line(stand.grid, -10, -92, -18, -112);
    line(stand.grid, 10, -92, 18, -112);
    line(stand.grid, -30, -112, 30, -112);
    line(stand.grid, 0, -112, 0, -118);

    return scene;
}

Scene makeSun() {
    Scene scene;
    scene.id = "sun";
    scene.title = "Солнышко (цветная сцена)";
    scene.backgroundTop = 0xFF7EC8F2;
    scene.backgroundBottom = 0xFFE6F7FF;

    SceneLayer& rays = addLayer(scene, 0xFFFFA726);
    sunRays(rays.grid, 0, 0, 62, 104, 32);

    SceneLayer& disk = addLayer(scene, 0xFFFFCA28);
    disk.grid.fillCircle(0, 0, 58);
    SceneLayer& diskEdge = addLayer(scene, 0xFFFFB300);
    circle(diskEdge.grid, 0, 0, 58);

    SceneLayer& cheeks = addLayer(scene, 0xFFFF8A65);
    cheeks.grid.fillCircle(-32, -8, 9);
    cheeks.grid.fillCircle(32, -8, 9);

    SceneLayer& eyes = addLayer(scene, 0xFF3E2723);
    eyes.grid.fillCircle(-20, 18, 6);
    eyes.grid.fillCircle(20, 18, 6);
    eyes.grid.fillCircle(-18, 20, 2);
    eyes.grid.fillCircle(22, 20, 2);

    // Улыбка из отдельных отрезков.
    SceneLayer& smile = addLayer(scene, 0xFF3E2723);
    int prevX = 0;
    int prevY = 0;
    bool first = true;
    for (int i = 0; i <= 20; ++i) {
        const double angle = kPi + kPi * i / 20.0; // нижняя половина
        const int x = static_cast<int>(std::lround(30 * std::cos(angle)));
        const int y = static_cast<int>(std::lround(-16 + 12 * std::sin(angle)));
        if (!first) line(smile.grid, prevX, prevY, x, y);
        prevX = x;
        prevY = y;
        first = false;
    }

    // Немного травы внизу.
    SceneLayer& grass = addLayer(scene, 0xFF43A047);
    grass.grid.fillRect(-160, -120, 160, -108);
    for (int x = -150; x <= 150; x += 14) {
        line(grass.grid, x, -112, x + 3, -98);
        line(grass.grid, x + 3, -98, x + 6, -111);
    }

    return scene;
}

Scene makeBoat() {
    Scene scene;
    scene.id = "boat";
    scene.title = "Кораблик (цветная сцена)";
    scene.backgroundTop = 0xFF9AD7FF;
    scene.backgroundBottom = 0xFFE3F6FF;

    // Море.
    SceneLayer& sea = addLayer(scene, 0xFF1E88E5);
    sea.grid.fillRect(-160, -120, 160, -58);
    SceneLayer& deepSea = addLayer(scene, 0xFF1565C0);
    deepSea.grid.fillRect(-160, -120, 160, -92);

    // Солнце.
    SceneLayer& sunRays = addLayer(scene, 0xFFFFB300);
    sunRays.grid.fillCircle(-118, 82, 23);
    SceneLayer& sun = addLayer(scene, 0xFFFFD54F);
    sun.grid.fillCircle(-118, 82, 20);

    // Корпус.
    SceneLayer& hull = addLayer(scene, 0xFF8D6E63);
    fillPolygon(hull.grid, {{-72, -58}, {72, -58}, {48, -88}, {-48, -88}});
    SceneLayer& hullLine = addLayer(scene, 0xFF4E342E);
    line(hullLine.grid, -72, -58, 72, -58);
    line(hullLine.grid, -72, -58, -48, -88);
    line(hullLine.grid, 72, -58, 48, -88);
    line(hullLine.grid, -48, -88, 48, -88);

    // Мачта.
    SceneLayer& mast = addLayer(scene, 0xFF5D4037);
    line(mast.grid, 0, -88, 0, 46);

    // Паруса.
    SceneLayer& sails = addLayer(scene, 0xFFFFFFFF);
    fillTriangle(sails.grid, 4, 42, 4, -70, 66, -52);
    fillTriangle(sails.grid, -4, 38, -4, -66, -62, -50);
    SceneLayer& sailLine = addLayer(scene, 0xFF90A4AE);
    line(sailLine.grid, 4, 42, 4, -70);
    line(sailLine.grid, 4, 42, 66, -52);
    line(sailLine.grid, -4, 38, -4, -66);
    line(sailLine.grid, -4, 38, -62, -50);

    // Флажок.
    SceneLayer& flag = addLayer(scene, 0xFFE53935);
    fillTriangle(flag.grid, 0, 46, 0, 32, 30, 39);

    // Волны: сглаженная линия Ву.
    SceneLayer& waves = addLayer(scene, 0xFFB3E5FC);
    for (int y = -98; y >= -114; y -= 6) {
        for (int x = -150; x < 150; x += 34) {
            wuLine(waves.grid, x, y, x + 22, y + 3);
        }
    }

    // Чайки.
    SceneLayer& birds = addLayer(scene, 0xFF37474F);
    line(birds.grid, 72, 72, 80, 78);
    line(birds.grid, 80, 78, 88, 72);
    line(birds.grid, 96, 58, 103, 63);
    line(birds.grid, 103, 63, 110, 58);

    return scene;
}

} // namespace

std::vector<std::string> ids() {
    return {"house", "clock", "sun", "boat"};
}

std::string title(const std::string& id) {
    if (id == "house") return "Домик";
    if (id == "clock") return "Часы";
    if (id == "sun") return "Солнышко";
    if (id == "boat") return "Кораблик";
    return "Сцена";
}

Scene build(const std::string& id) {
    if (id == "clock") return makeClock();
    if (id == "sun") return makeSun();
    if (id == "boat") return makeBoat();
    return makeHouse();
}

} // namespace scenes
