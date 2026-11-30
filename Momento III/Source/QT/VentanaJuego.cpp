#include "VentanaJuego.h"
#include <algorithm>
#include <cmath>
#include <QBrush>
#include <QColor>
#include <QFocusEvent>
#include <QFont>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QString>

namespace {
QColor aQColor(const Color& c) { return QColor(c.r, c.g, c.b, c.a); }
}  // namespace

VentanaJuego::VentanaJuego(Aplicacion* app, QWidget* parent) : QWidget(parent), app_(app), audio_(app->recursos()) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(640, 360);
    resize(Escena::ANCHO, Escena::ALTO);
    timer_.setInterval(16);                                    // ≈ 60 cuadros por segundo
    connect(&timer_, &QTimer::timeout, this, [this]() {
        const double dt = reloj_.restart() / 1000.0;
        app_->actualizar(dt);
        audio_.reproducir(app_->tomarSonidos());              // efectos nuevos (saltos, disparos, menús…)
        audio_.aplicar(app_->estadoAudio(), dt);               // música y bucles de este momento
        if (app_->quiereSalir()) { close(); return; }
        update();
    });
    reloj_.start();
    timer_.start();
}

// ---------------------------------------------------------------- dibujo
void VentanaJuego::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.fillRect(rect(), QColor(0, 0, 0));
    escala_ = std::min(width() / static_cast<double>(Escena::ANCHO), height() / static_cast<double>(Escena::ALTO));
    offX_ = (width() - Escena::ANCHO * escala_) / 2.0;
    offY_ = (height() - Escena::ALTO * escala_) / 2.0;
    p.translate(offX_, offY_);
    p.scale(escala_, escala_);
    p.setClipRect(QRectF(0, 0, Escena::ANCHO, Escena::ALTO));
    app_->dibujar(escena_);
    for (const Cmd& c : escena_.cmds) dibujarComando(p, c);
}

const QPixmap& VentanaJuego::imagen(const std::string& clave) {
    auto it = imagenes_.find(clave);
    if (it == imagenes_.end()) {
        const std::string ruta = app_->recursos().rutaImagen(clave);
        it = imagenes_.emplace(clave, QPixmap(QString::fromUtf8(ruta.c_str()))).first;
    }
    return it->second;
}

void VentanaJuego::dibujarComando(QPainter& p, const Cmd& c) {
    switch (c.tipo) {
        case TipoCmd::RECT:
        case TipoCmd::ELIPSE: {
            p.setPen(c.grosor > 0.0 ? QPen(aQColor(c.borde), c.grosor) : QPen(Qt::NoPen));
            p.setBrush(c.relleno.a > 0 ? QBrush(aQColor(c.relleno)) : QBrush(Qt::NoBrush));
            const QRectF r(c.x, c.y, c.w, c.h);
            if (c.tipo == TipoCmd::ELIPSE) p.drawEllipse(r);
            else if (c.radio > 0.0) p.drawRoundedRect(r, c.radio, c.radio);
            else p.drawRect(r);
            break;
        }
        case TipoCmd::LINEA:
            p.setPen(QPen(aQColor(c.borde), c.grosor));
            p.drawLine(QPointF(c.x, c.y), QPointF(c.w, c.h));
            break;
        case TipoCmd::POLIGONO: {
            QPolygonF poly;
            for (const Vector2D& v : c.pts) poly << QPointF(v.x, v.y);
            p.setPen(c.grosor > 0.0 ? QPen(aQColor(c.borde), c.grosor) : QPen(Qt::NoPen));
            p.setBrush(c.relleno.a > 0 ? QBrush(aQColor(c.relleno)) : QBrush(Qt::NoBrush));
            p.drawPolygon(poly);
            break;
        }
        case TipoCmd::TEXTO: {
            QFont f;
            f.setPixelSize(c.tam);
            f.setBold(c.negrita);
            p.setFont(f);
            p.setPen(aQColor(c.relleno));
            const double ancho = 2400.0, alto = c.tam * 1.6;
            const QString txt = QString::fromUtf8(c.texto.c_str());
            if (c.alin == Alineacion::CENTRO) p.drawText(QRectF(c.x - ancho / 2, c.y, ancho, alto), Qt::AlignHCenter | Qt::AlignTop, txt);
            else if (c.alin == Alineacion::DER) p.drawText(QRectF(c.x - ancho, c.y, ancho, alto), Qt::AlignRight | Qt::AlignTop, txt);
            else p.drawText(QRectF(c.x, c.y, ancho, alto), Qt::AlignLeft | Qt::AlignTop, txt);
            break;
        }
        case TipoCmd::SPRITE: {
            const QPixmap& pm = imagen(c.clave);
            if (pm.isNull()) break;
            p.save();
            p.setOpacity(c.opacidad);
            if (c.aditivo) p.setCompositionMode(QPainter::CompositionMode_Plus);
            if (std::fabs(c.rot) > 1e-9) {                        // giro (horario) alrededor de (px, py)
                p.translate(c.px, c.py);
                p.rotate(c.rot * 180.0 / 3.14159265358979323846);
                p.translate(-c.px, -c.py);
            }
            const QRectF origen = c.sw > 0.0 ? QRectF(c.sx, c.sy, c.sw, c.sh) : QRectF(0, 0, pm.width(), pm.height());
            if (c.espejo) {                                        // reflejo horizontal dentro del rectángulo destino
                p.translate(c.x + c.w, c.y);
                p.scale(-1.0, 1.0);
                p.drawPixmap(QRectF(0, 0, c.w, c.h), pm, origen);
            } else {
                p.drawPixmap(QRectF(c.x, c.y, c.w, c.h), pm, origen);
            }
            p.restore();
            break;
        }
    }
}

// ---------------------------------------------------------------- entrada
QPointF VentanaJuego::aLogico(const QPointF& px) const {
    return QPointF((px.x() - offX_) / escala_, (px.y() - offY_) / escala_);
}

bool VentanaJuego::traducirTecla(int k, Tecla& t) {
    switch (k) {
        case Qt::Key_A: case Qt::Key_Left: t = Tecla::IZQUIERDA; return true;
        case Qt::Key_D: case Qt::Key_Right: t = Tecla::DERECHA; return true;
        case Qt::Key_W: case Qt::Key_Up: t = Tecla::ARRIBA; return true;
        case Qt::Key_S: case Qt::Key_Down: t = Tecla::ABAJO; return true;
        case Qt::Key_Space: t = Tecla::SALTO; return true;
        case Qt::Key_Shift: t = Tecla::CORRER; return true;
        case Qt::Key_E: t = Tecla::INTERACTUAR; return true;
        case Qt::Key_Q: t = Tecla::HABILIDAD; return true;
        case Qt::Key_P: case Qt::Key_Escape: t = Tecla::PAUSA; return true;
        case Qt::Key_Return: case Qt::Key_Enter: t = Tecla::ACEPTAR; return true;
        case Qt::Key_H: t = Tecla::PISTA; return true;
        case Qt::Key_F1: t = Tecla::CONOS; return true;
        case Qt::Key_F2: t = Tecla::COLISIONES; return true;
        case Qt::Key_T: t = Tecla::SKIN; return true;
        case Qt::Key_M: t = Tecla::SILENCIO; return true;
        default: return false;
    }
}

void VentanaJuego::keyPressEvent(QKeyEvent* ev) {
    if (ev->isAutoRepeat()) return;
    Tecla t;
    if (!traducirTecla(ev->key(), t)) { QWidget::keyPressEvent(ev); return; }
    app_->teclaPresionada(t);
    if (t == Tecla::SALTO && app_->estado() != EstadoJuego::JUGANDO) app_->teclaPresionada(Tecla::ACEPTAR);   // espacio también acepta en los menús
}

void VentanaJuego::keyReleaseEvent(QKeyEvent* ev) {
    if (ev->isAutoRepeat()) return;
    Tecla t;
    if (traducirTecla(ev->key(), t)) app_->teclaSoltada(t);
    else QWidget::keyReleaseEvent(ev);
}

namespace {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
QPointF posicionDe(const QMouseEvent* ev) { return ev->position(); }
#else
QPointF posicionDe(const QMouseEvent* ev) { return QPointF(ev->pos()); }
#endif
}  // namespace

void VentanaJuego::mouseMoveEvent(QMouseEvent* ev) {
    const QPointF l = aLogico(posicionDe(ev));
    app_->mouseMovido(l.x(), l.y());
}
void VentanaJuego::mousePressEvent(QMouseEvent* ev) {
    if (ev->button() != Qt::LeftButton) return;
    const QPointF l = aLogico(posicionDe(ev));
    app_->mouseBoton(true, l.x(), l.y());
}
void VentanaJuego::mouseReleaseEvent(QMouseEvent* ev) {
    if (ev->button() != Qt::LeftButton) return;
    const QPointF l = aLogico(posicionDe(ev));
    app_->mouseBoton(false, l.x(), l.y());
}
void VentanaJuego::focusOutEvent(QFocusEvent* ev) {
    app_->perdioFoco();                                        // al salir de la ventana, el juego se pausa
    QWidget::focusOutEvent(ev);
}
