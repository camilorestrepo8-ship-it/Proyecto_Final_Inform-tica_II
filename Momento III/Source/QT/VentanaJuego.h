#pragma once
// =============================================================================================
// CAPA Qt (la ÚNICA que depende de Qt): una ventana que reenvía teclado/mouse a la Aplicación (src/juego), pinta
// la Escena que ella produce con QPainter y le entrega a AudioQt los sonidos que la Aplicación pide. Compatible con Qt 5.15 y Qt 6. Sin Q_OBJECT (no usa signals/slots propios),
// así que no necesita moc.
// =============================================================================================
#include <map>
#include <string>
#include <QElapsedTimer>
#include <QPixmap>
#include <QPointF>
#include <QTimer>
#include <QWidget>
#include "AudioQt.h"
#include "../gui/Dibujo.h"
#include "../juego/Aplicacion.h"

class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QPainter;

class VentanaJuego : public QWidget {
public:
    explicit VentanaJuego(Aplicacion* app, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* ev) override;
    void keyPressEvent(QKeyEvent* ev) override;
    void keyReleaseEvent(QKeyEvent* ev) override;
    void mouseMoveEvent(QMouseEvent* ev) override;
    void mousePressEvent(QMouseEvent* ev) override;
    void mouseReleaseEvent(QMouseEvent* ev) override;
    void focusOutEvent(QFocusEvent* ev) override;

private:
    void dibujarComando(QPainter& p, const Cmd& c);
    const QPixmap& imagen(const std::string& clave);
    QPointF aLogico(const QPointF& pixelWidget) const;       // píxel de la ventana → sistema lógico 1280×720
    static bool traducirTecla(int tecla, Tecla& out);

    Aplicacion* app_;
    AudioQt audio_;
    QTimer timer_;
    QElapsedTimer reloj_;
    Escena escena_;
    std::map<std::string, QPixmap> imagenes_;
    double escala_ = 1.0, offX_ = 0.0, offY_ = 0.0;           // letterbox 16:9
};
