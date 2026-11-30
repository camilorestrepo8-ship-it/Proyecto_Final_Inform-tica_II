// CABECERAS DE SIMULACIÓN DE Qt — solo para comprobar que src/qt/* es coherente con la API de Qt cuando no hay Qt instalado
// (g++ -fsyntax-only). NO es Qt: no dibuja nada. Las firmas copian las de Qt 5.15 / Qt 6 que usa el proyecto.
// -DMOCK_QT6 simula Qt 6 (QMouseEvent::position()); sin él, Qt 5 (QMouseEvent::pos()).
#pragma once
#include <string>
#include <functional>

#define QT_VERSION_CHECK(a, b, c) (((a) << 16) | ((b) << 8) | (c))
#ifdef MOCK_QT6
#define QT_VERSION QT_VERSION_CHECK(6, 5, 0)
#else
#define QT_VERSION QT_VERSION_CHECK(5, 15, 2)
#endif
typedef double qreal;
typedef long long qint64;

namespace Qt {
enum Key { Key_A = 'A', Key_D = 'D', Key_W = 'W', Key_S = 'S', Key_E = 'E', Key_Q = 'Q', Key_P = 'P', Key_H = 'H', Key_T = 'T', Key_M = 'M',
           Key_Left = 0x01000012, Key_Right = 0x01000014, Key_Up = 0x01000013, Key_Down = 0x01000015, Key_Space = 0x20,
           Key_Shift = 0x01000020, Key_Escape = 0x01000000, Key_Return = 0x01000004, Key_Enter = 0x01000005, Key_F1 = 0x01000030,
           Key_F2 = 0x01000031 };
enum AlignmentFlag { AlignLeft = 1, AlignRight = 2, AlignHCenter = 4, AlignTop = 32 };
enum FocusPolicy { StrongFocus = 11 };
enum PenStyle { NoPen = 0 };
enum BrushStyle { NoBrush = 0 };
enum MouseButton { LeftButton = 1 };
}  // namespace Qt

struct QString {
    std::string s;
    QString() = default;
    QString(const char* c) : s(c) {}
    static QString fromUtf8(const char* c) { return QString(c); }
    static QString fromLocal8Bit(const char* c) { return QString(c); }
    std::string toStdString() const { return s; }
    bool isEmpty() const { return s.empty(); }
};
inline QString operator+(const QString& a, const QString& b) { QString r; r.s = a.s + b.s; return r; }

struct QPoint { int x() const { return 0; } int y() const { return 0; } };
struct QPointF { double X, Y; QPointF(double x = 0, double y = 0) : X(x), Y(y) {} QPointF(const QPoint&) : X(0), Y(0) {}
                 double x() const { return X; } double y() const { return Y; } };
struct QRect {};
struct QRectF { QRectF(double, double, double, double) {} };
struct QPolygonF { QPolygonF& operator<<(const QPointF&) { return *this; } };
struct QColor { QColor(int, int, int, int = 255) {} };
struct QBrush { QBrush(const QColor&) {} QBrush(Qt::BrushStyle) {} };
struct QPen { QPen(Qt::PenStyle) {} QPen(const QColor&, double) {} };
struct QFont { void setPixelSize(int) {} void setBold(bool) {} };
struct QPixmap { QPixmap() {} QPixmap(const QString&) {} bool isNull() const { return false; } int width() const { return 1; } int height() const { return 1; } };

struct QPaintDevice { virtual ~QPaintDevice() = default; };
struct QPainter {
    enum RenderHint { Antialiasing = 1, SmoothPixmapTransform = 4 };
    enum CompositionMode { CompositionMode_SourceOver = 0, CompositionMode_Plus = 12 };
    explicit QPainter(QPaintDevice*) {}
    void setRenderHint(RenderHint, bool = true) {}
    void fillRect(const QRect&, const QColor&) {}
    void translate(double, double) {}
    void scale(double, double) {}
    void rotate(qreal) {}
    void setClipRect(const QRectF&) {}
    void drawRect(const QRectF&) {}
    void drawRoundedRect(const QRectF&, qreal, qreal) {}
    void drawEllipse(const QRectF&) {}
    void drawLine(const QPointF&, const QPointF&) {}
    void drawPolygon(const QPolygonF&) {}
    void setPen(const QPen&) {}
    void setPen(const QColor&) {}
    void setPen(Qt::PenStyle) {}
    void setBrush(const QBrush&) {}
    void setFont(const QFont&) {}
    void drawText(const QRectF&, int, const QString&) {}
    void save() {}
    void restore() {}
    void setOpacity(qreal) {}
    void setCompositionMode(CompositionMode) {}
    void drawPixmap(const QRectF&, const QPixmap&, const QRectF&) {}
};

struct QEvent { virtual ~QEvent() = default; };
struct QPaintEvent : QEvent {};
struct QFocusEvent : QEvent {};
struct QKeyEvent : QEvent { int key() const { return 0; } bool isAutoRepeat() const { return false; } };
struct QMouseEvent : QEvent {
    Qt::MouseButton button() const { return Qt::LeftButton; }
#ifdef MOCK_QT6
    QPointF position() const { return QPointF(); }
#else
    QPoint pos() const { return QPoint(); }
#endif
};

struct QObject {
    virtual ~QObject() = default;
    template <class S, class Sig, class R, class F> static void connect(const S*, Sig, const R*, F) {}
};
struct QTimer : QObject { void setInterval(int) {} void start() {} void timeout() {} };
struct QElapsedTimer { void start() {} qint64 restart() { return 16; } };

struct QWidget : QObject, QPaintDevice {
    explicit QWidget(QWidget* = nullptr) {}
    void setFocusPolicy(Qt::FocusPolicy) {}
    void setMouseTracking(bool) {}
    void setMinimumSize(int, int) {}
    void resize(int, int) {}
    int width() const { return 0; }
    int height() const { return 0; }
    QRect rect() const { return QRect(); }
    void update() {}
    bool close() { return true; }
    void show() {}
    void setWindowTitle(const QString&) {}
    virtual void paintEvent(QPaintEvent*) {}
    virtual void keyPressEvent(QKeyEvent*) {}
    virtual void keyReleaseEvent(QKeyEvent*) {}
    virtual void mouseMoveEvent(QMouseEvent*) {}
    virtual void mousePressEvent(QMouseEvent*) {}
    virtual void mouseReleaseEvent(QMouseEvent*) {}
    virtual void focusOutEvent(QFocusEvent*) {}
};
struct QCoreApplication { static QString applicationDirPath() { return QString(); } };
struct QApplication : QCoreApplication { QApplication(int&, char**) {} int exec() { return 0; } };
struct QDir { QString p; QDir(const QString& q) : p(q) {} static QString currentPath() { return QString(); } static QString homePath() { return QString(); }
              QString absolutePath() const { return p; } };
struct QFileInfo { QFileInfo(const QString&) {} bool exists() const { return true; } };
struct QMessageBox { static void critical(QWidget*, const QString&, const QString&) {} };

// ---- Qt Multimedia (solo lo que usa src/qt/AudioQt.cpp) ----
struct QUrl { static QUrl fromLocalFile(const QString&) { return QUrl(); } };
struct QSoundEffect : QObject {
    enum Loop { Infinite = -2 };
    enum Status { Null, Loading, Ready, Error };
    explicit QSoundEffect(QObject* = nullptr) {}
    void setSource(const QUrl&) {}
    void setLoopCount(int) {}
    void setVolume(float) {}
    bool isPlaying() const { return false; }
    Status status() const { return Ready; }
    void play() {}
    void stop() {}
};
#ifdef MOCK_QT6
struct QAudioOutput : QObject { explicit QAudioOutput(QObject* = nullptr) {} void setVolume(float) {} };
struct QMediaPlayer : QObject {
    enum Loops { Infinite = -1, Once = 1 };
    explicit QMediaPlayer(QObject* = nullptr) {}
    void setAudioOutput(QAudioOutput*) {}
    void setSource(const QUrl&) {}
    void setLoops(int) {}
    void play() {}
    void stop() {}
};
#else
struct QMediaPlayer : QObject {
    enum MediaStatus { UnknownMediaStatus, NoMedia, LoadingMedia, LoadedMedia, StalledMedia, BufferingMedia, BufferedMedia, EndOfMedia, InvalidMedia };
    explicit QMediaPlayer(QObject* = nullptr) {}
    void mediaStatusChanged(MediaStatus) {}
    void setMedia(const QUrl&) {}
    void setVolume(int) {}
    void setPosition(qint64) {}
    void play() {}
    void stop() {}
};
#endif
