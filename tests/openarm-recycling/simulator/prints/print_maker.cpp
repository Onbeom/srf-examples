#include "prints/print_maker.hpp"

#include <QFont>
#include <QLinearGradient>
#include <QPolygonF>

#include <cmath>
#include <stdexcept>

namespace openarm_recycling {

using srf_engine::Json;

namespace {

constexpr int kWidth = 512, kHeight = 256;  // 한 바퀴 x 높이

QColor contrast(const QColor& on, Dice& dice) {  // 읽히는 글자색
  const bool dark = 0.3 * on.redF() + 0.59 * on.greenF() + 0.11 * on.blueF() < 0.5;
  return QColor::fromHsvF(static_cast<float>(dice.range(0.0, 0.999)), static_cast<float>(dice.chance(0.6) ? 0.0 : dice.range(0.3, 0.9)), static_cast<float>(dark ? dice.range(0.8, 1.0) : dice.range(0.0, 0.3)));
}

}  // namespace

PrintMaker::PrintMaker(const Json& values, std::filesystem::path folder) : values_(values), folder_(std::move(folder)) { std::filesystem::create_directories(folder_); }

Print PrintMaker::next(Dice& dice) {
  const QColor main = color(dice), second = color(dice), ink = contrast(main, dice);
  Print print{{}, {main.redF(), main.greenF(), main.blueF()}, dice.range(values_["gloss"]), dice.range(values_["roughness"]), dice.chance(values_["metallic"]) ? dice.range(0.4, 1.0) : 0.0};
  QImage image(kWidth, kHeight, QImage::Format_RGB888);
  image.fill(main);
  if (!dice.chance(values_["plain"])) {
    QPainter paint(&image);
    paint.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    background(paint, main, second, dice);
    if (dice.chance(values_["blobs"])) blobs(paint, color(dice), dice);
    const double x = dice.range(0.0, kWidth), other = x + kWidth * (dice.chance(0.6) ? 0.5 : dice.range(0.3, 0.7));  // 앞면과 뒷면
    const bool logos = dice.chance(values_["logo"]), texts = dice.chance(values_["words"]);
    const QColor badge = color(dice);
    for (const double at : {x, other}) {
      if (logos) logo(paint, badge, contrast(badge, dice), at, dice);
      if (texts) words(paint, ink, at, dice);
    }
    if (dice.chance(values_["small_print"])) small_print(paint, x + kWidth * dice.range(0.2, 0.35), dice);
  }
  return save(image, std::move(print));
}

Print PrintMaker::save(const QImage& image, Print print) {
  print.path = std::filesystem::absolute(folder_ / (std::to_string(++made_) + ".png")).string();
  if (!image.save(QString::fromStdString(print.path), "PNG", 90)) throw std::runtime_error("cannot write " + print.path);  // 90 = 거의 누르지 않는다 (빠르다)
  return print;
}

// 단마다 글줄, 큰 제목, 이따금 사진 자리
Print PrintMaker::page(Dice& dice) {
  const QColor paper = dice.chance(0.25) ? color(dice).lighter(150) : QColor::fromHsvF(0.12F, static_cast<float>(dice.range(0.0, 0.15)), static_cast<float>(dice.range(0.75, 1.0))), ink = QColor::fromHsvF(0.6F, 0.2F, static_cast<float>(dice.range(0.05, 0.35)));
  QImage image(kWidth, kHeight * 2, QImage::Format_RGB888);
  image.fill(paper);
  QPainter paint(&image);
  const int columns = 1 + static_cast<int>(dice.index(4)), line = 6 + static_cast<int>(dice.index(6));
  const double wide = 1.0 * kWidth / columns;
  if (dice.chance(0.7)) words(paint, contrast(paper, dice), kWidth / 2.0, dice);
  for (int i = 0; i < columns; ++i) for (double y = dice.range(20.0, 160.0); y < 2 * kHeight - 20; y += line) {
    if (dice.chance(0.03)) {
      const double high = dice.range(40.0, 140.0);
      paint.fillRect(QRectF(i * wide + 8, y, wide - 16, high), color(dice)), y += high + line;
    }
    if (!dice.chance(0.08)) paint.fillRect(QRectF(i * wide + 8, y, (wide - 16) * (dice.chance(0.8) ? 1.0 : dice.range(0.3, 0.9)), line * 0.4), ink);
  }
  paint.end();
  return save(image, {{}, {paper.redF(), paper.greenF(), paper.blueF()}, 0.1, 0.9, 0.0});
}

QColor PrintMaker::color(Dice& dice) const {
  const double kind = dice.range(0.0, 1.0);  // 흰색 · 검정 · 은색이 진짜 겉그림에 흔하다
  const auto hsv = [](double h, double s, double v) { return QColor::fromHsvF(static_cast<float>(h), static_cast<float>(s), static_cast<float>(v)); };
  if (kind < 0.15) return hsv(0.0, 0.0, dice.range(0.85, 1.0));
  if (kind < 0.27) return hsv(dice.range(0.0, 0.999), dice.range(0.0, 0.3), dice.range(0.02, 0.2));
  if (kind < 0.37) return hsv(dice.range(0.0, 0.999), 0.05, dice.range(0.5, 0.8));
  return hsv(dice.range(0.0, 0.999), dice.range(0.35, 1.0), dice.range(0.3, 1.0));
}

QString PrintMaker::word(Dice& dice) const {
  if (dice.chance(values_["korean"])) {
    QString text;
    for (int i = 0, n = 2 + static_cast<int>(dice.index(3)); i < n; ++i) text += QChar(static_cast<char16_t>(0xAC00 + dice.index(11172) / 28 * 28 + (dice.chance(0.3) ? 4 : 0)));  // 받침 없음 또는 ㄴ
    return text;
  }
  static const QString first = "BCDFGHJKLMNPRSTVWZ", vowels = "AEIOUY";
  QString text;
  for (int i = 0, n = 1 + static_cast<int>(dice.index(3)); i < n; ++i) text += first[static_cast<int>(dice.index(18))], text += vowels[static_cast<int>(dice.index(6))];
  if (dice.chance(0.6)) text += first[static_cast<int>(dice.index(18))];
  return dice.chance(0.5) ? text : text.left(1) + text.mid(1).toLower();
}

void PrintMaker::background(QPainter& paint, const QColor& main, const QColor& second, Dice& dice) const {
  paint.setPen(Qt::NoPen);
  switch (dice.index(6)) {
    case 0: break;  // 한 색
    case 1: {       // 위아래로 번진다
      QLinearGradient fade(0, 0, 0, kHeight);
      fade.setColorAt(0, main), fade.setColorAt(1, second);
      paint.fillRect(0, 0, kWidth, kHeight, fade);
      break;
    }
    case 2:  // 둘레를 도는 띠
      for (int i = 0, n = 1 + static_cast<int>(dice.index(5)); i < n; ++i) paint.fillRect(QRectF(0, dice.range(0.0, kHeight), kWidth, dice.range(4.0, 70.0)), i % 2 ? color(dice) : second);
      break;
    case 3:  // 세로 면
      for (int i = 0, n = 1 + static_cast<int>(dice.index(3)); i < n; ++i) paint.fillRect(QRectF(dice.range(0.0, kWidth), 0, dice.range(20.0, 160.0), kHeight), i % 2 ? color(dice) : second);
      break;
    case 4: {  // 물결로 나눈 두 색
      QPolygonF edge{QPointF(kWidth, kHeight), QPointF(0, kHeight)};
      const double level = dice.range(0.3, 0.8) * kHeight, high = dice.range(5.0, 50.0), phase = dice.angle();
      const int waves = 1 + static_cast<int>(dice.index(3));
      for (int x = 0; x <= kWidth; x += 8) edge << QPointF(x, level + high * std::sin(2.0 * 3.14159265 * waves * x / kWidth + phase));
      paint.setBrush(second), paint.drawPolygon(edge);
      break;
    }
    default: {  // 큰 그림 하나 (앞뒤로)
      paint.setBrush(second);
      const double x = dice.range(0.0, kWidth), w = dice.range(80.0, 220.0), h = dice.range(80.0, 260.0), y = dice.range(0.2, 0.8) * kHeight;
      for (const double at : {x - kWidth, x - kWidth / 2.0, x, x + kWidth / 2.0}) paint.drawEllipse(QPointF(at, y), w / 2, h / 2);
    }
  }
}

void PrintMaker::blobs(QPainter& paint, const QColor& color, Dice& dice) const {
  QColor seen = color;
  for (int i = 0, n = 3 + static_cast<int>(dice.index(12)); i < n; ++i) {
    seen.setAlphaF(static_cast<float>(dice.range(0.3, 1.0)));
    paint.setBrush(seen);
    QPolygonF shape;
    const double x = dice.range(0.0, kWidth), y = dice.range(0.0, kHeight), size = std::exp(dice.range(std::log(4.0), std::log(60.0)));
    for (int k = 0; k < 14; ++k) {
      const double a = k * 2.0 * 3.14159265 / 14, r = size * dice.range(0.6, 1.2);
      shape << QPointF(x + r * std::cos(a), y + r * std::sin(a));
    }
    for (const double turn : {-kWidth, 0, kWidth}) paint.drawPolygon(shape.translated(turn, 0));
  }
}

void PrintMaker::logo(QPainter& paint, const QColor& color, const QColor& ink, double x, Dice& dice) const {
  const double size = dice.range(30.0, 90.0), y = dice.range(0.2, 0.7) * kHeight, squeeze = dice.range(0.6, 1.4);
  const int corners = 3 + static_cast<int>(dice.index(8));
  const double inner = dice.chance(0.4) ? dice.range(0.4, 0.8) : 1.0;  // 별
  QPolygonF shape;
  const int points = corners > 8 ? 40 : corners * 2;
  for (int k = 0; k < points; ++k) {
    const double a = (k + 0.5) * 2.0 * 3.14159265 / points, r = size * (k % 2 && corners <= 8 ? inner : 1.0);
    shape << QPointF(x + r * std::cos(a) * squeeze, y + r * std::sin(a));
  }
  QFont font(QString::fromStdString(dice.pick(values_["fonts"])));
  font.setPixelSize(static_cast<int>(size)), font.setBold(true);
  const QString letter = word(dice).left(1);
  for (const double turn : {-kWidth, 0, kWidth}) {
    paint.setPen(dice.chance(0.3) ? QPen(ink, 3) : QPen(Qt::NoPen)), paint.setBrush(color);
    paint.drawPolygon(shape.translated(turn, 0));
    paint.setPen(ink), paint.setFont(font);
    paint.drawText(QRectF(x + turn - size, y - size, 2 * size, 2 * size), Qt::AlignCenter, letter);
  }
}

void PrintMaker::words(QPainter& paint, const QColor& ink, double x, Dice& dice) const {
  const bool upright = dice.chance(0.3);  // 캔을 눕혀 읽는 글자
  double y = dice.range(0.1, 0.7) * kHeight;
  for (int i = 0, n = 1 + static_cast<int>(dice.index(3)); i < n; ++i) {
    QFont font(QString::fromStdString(dice.pick(values_["fonts"])));
    const double size = i == 0 ? dice.range(30.0, 95.0) : dice.range(10.0, 32.0);
    font.setPixelSize(static_cast<int>(size)), font.setBold(dice.chance(0.6)), font.setItalic(dice.chance(0.3));
    const QString text = word(dice) + (i && dice.chance(0.5) ? " " + word(dice) : QString());
    paint.setFont(font), paint.setPen(ink);
    for (const double turn : {-kWidth, 0, kWidth}) {
      paint.save();
      paint.translate(x + turn, y);
      if (upright) paint.rotate(-90);
      paint.drawText(QRectF(-250, -size, 500, 2 * size), Qt::AlignCenter, text);
      paint.restore();
    }
    y += size * 0.9;
  }
}

void PrintMaker::small_print(QPainter& paint, double x, Dice& dice) const {
  const double y = dice.range(0.1, 0.5) * kHeight, w = dice.range(40.0, 90.0);
  const bool light = dice.chance(0.5);
  if (dice.chance(0.6)) paint.fillRect(QRectF(x, y, w, dice.range(60.0, 120.0)), light ? Qt::white : color(dice));
  for (double line = y + 4; line < y + 50; line += 5) paint.fillRect(QRectF(x + 4, line, (w - 8) * dice.range(0.5, 1.0), 2), light ? Qt::darkGray : Qt::lightGray);
  if (dice.chance(0.6)) {  // 바코드
    const double top = y + 54;
    paint.fillRect(QRectF(x, top, w, 34), Qt::white);
    for (double bar = x + 4; bar < x + w - 6;) {
      const double thick = dice.range(1.0, 3.5);
      paint.fillRect(QRectF(bar, top + 3, thick, 28), Qt::black);
      bar += thick + dice.range(1.0, 3.5);
    }
  }
}

}  // namespace openarm_recycling
