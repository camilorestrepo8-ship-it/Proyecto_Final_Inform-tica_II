#pragma once
// =============================================================================================
// CAPA DE DIBUJO SIN Qt
// El juego no dibuja directamente: cada cuadro construye una «Escena», que es una lista ordenada de comandos
// de dibujo en coordenadas de PANTALLA (1280×720). La capa Qt (src/qt) solo traduce cada comando a QPainter.
// Esto permite (1) probar el dibujo sin ventana, (2) volcar una escena a JSON y renderizarla con otra
// herramienta, y (3) cambiar de librería gráfica sin tocar la lógica.
// =============================================================================================
#include <sstream>
#include <string>
#include <vector>
#include "../nucleo/Vector2D.h"

struct Color {
    int r = 255, g = 255, b = 255, a = 255;
    constexpr Color() = default;
    constexpr Color(int r_, int g_, int b_, int a_ = 255) : r(r_), g(g_), b(b_), a(a_) {}
    constexpr Color conAlfa(int a_) const { return Color(r, g, b, a_); }
};

enum class TipoCmd { RECT, LINEA, ELIPSE, POLIGONO, TEXTO, SPRITE };
enum class Alineacion { IZQ, CENTRO, DER };

struct Cmd {
    TipoCmd tipo = TipoCmd::RECT;
    // geometría de destino. RECT/ELIPSE/SPRITE: esquina sup. izq. y tamaño. LINEA: (x,y)→(w,h) = (x2,y2).
    double x = 0, y = 0, w = 0, h = 0;
    Color relleno{0, 0, 0, 0};          // alfa 0 = sin relleno
    Color borde{0, 0, 0, 0};            // se dibuja si grosor > 0
    double grosor = 0;
    double radio = 0;                   // esquinas redondeadas (RECT)
    // texto
    std::string texto;
    int tam = 16;
    bool negrita = false;
    Alineacion alin = Alineacion::IZQ;
    // sprite
    std::string clave;                  // nombre lógico de la imagen (Recursos)
    double sx = 0, sy = 0, sw = 0, sh = 0;   // recorte de la imagen; sw == 0 → imagen completa
    bool espejo = false;                // reflejo horizontal
    double rot = 0.0;                   // radianes, alrededor de (px, py) en pantalla
    double px = 0, py = 0;
    double opacidad = 1.0;
    bool aditivo = false;               // mezcla aditiva (luces)
    // polígono
    std::vector<Vector2D> pts;
};

class Escena {
public:
    static constexpr int ANCHO = 1280;
    static constexpr int ALTO = 720;
    std::vector<Cmd> cmds;

    void limpiar() { cmds.clear(); }

    void rect(double x, double y, double w, double h, Color relleno, Color borde = Color(0, 0, 0, 0), double grosor = 0,
              double radio = 0) {
        Cmd c; c.tipo = TipoCmd::RECT; c.x = x; c.y = y; c.w = w; c.h = h; c.relleno = relleno; c.borde = borde;
        c.grosor = grosor; c.radio = radio; cmds.push_back(c);
    }
    void linea(double x1, double y1, double x2, double y2, Color col, double grosor = 1.0) {
        Cmd c; c.tipo = TipoCmd::LINEA; c.x = x1; c.y = y1; c.w = x2; c.h = y2; c.borde = col; c.grosor = grosor;
        cmds.push_back(c);
    }
    void elipse(double cx, double cy, double rx, double ry, Color relleno, Color borde = Color(0, 0, 0, 0), double grosor = 0) {
        Cmd c; c.tipo = TipoCmd::ELIPSE; c.x = cx - rx; c.y = cy - ry; c.w = 2 * rx; c.h = 2 * ry; c.relleno = relleno;
        c.borde = borde; c.grosor = grosor; cmds.push_back(c);
    }
    void poligono(const std::vector<Vector2D>& pts, Color relleno, Color borde = Color(0, 0, 0, 0), double grosor = 0) {
        Cmd c; c.tipo = TipoCmd::POLIGONO; c.pts = pts; c.relleno = relleno; c.borde = borde; c.grosor = grosor;
        cmds.push_back(c);
    }
    // (x, y) = ancla del texto: izquierda, centro o derecha según 'alin'; y = línea base superior aproximada (arriba del texto)
    void texto(double x, double y, const std::string& t, int tam, Color col, Alineacion alin = Alineacion::IZQ, bool negrita = false) {
        Cmd c; c.tipo = TipoCmd::TEXTO; c.x = x; c.y = y; c.texto = t; c.tam = tam; c.relleno = col; c.alin = alin;
        c.negrita = negrita; cmds.push_back(c);
    }
    // Sprite: destino (x, y, w, h); recorte (sx, sy, sw, sh) opcional.
    Cmd& sprite(const std::string& clave, double x, double y, double w, double h) {
        Cmd c; c.tipo = TipoCmd::SPRITE; c.clave = clave; c.x = x; c.y = y; c.w = w; c.h = h; cmds.push_back(c);
        return cmds.back();
    }

    std::string aJson() const;     // para volcar la escena (herramientas de verificación)
};

inline std::string jsonEscapar(const std::string& s) {
    std::string o;
    for (char ch : s) {
        if (ch == '"' || ch == '\\') { o += '\\'; o += ch; }
        else if (ch == '\n') o += "\\n";
        else o += ch;
    }
    return o;
}

inline std::string Escena::aJson() const {
    std::ostringstream o;
    o << "{\"ancho\":" << ANCHO << ",\"alto\":" << ALTO << ",\"cmds\":[\n";
    auto col = [&](const Color& c) { o << "[" << c.r << "," << c.g << "," << c.b << "," << c.a << "]"; };
    for (std::size_t i = 0; i < cmds.size(); ++i) {
        const Cmd& c = cmds[i];
        o << "{\"t\":" << static_cast<int>(c.tipo) << ",\"x\":" << c.x << ",\"y\":" << c.y << ",\"w\":" << c.w << ",\"h\":" << c.h;
        o << ",\"rel\":"; col(c.relleno); o << ",\"bor\":"; col(c.borde);
        o << ",\"gr\":" << c.grosor << ",\"rad\":" << c.radio;
        if (c.tipo == TipoCmd::TEXTO)
            o << ",\"txt\":\"" << jsonEscapar(c.texto) << "\",\"tam\":" << c.tam << ",\"neg\":" << (c.negrita ? 1 : 0) << ",\"al\":" << static_cast<int>(c.alin);
        if (c.tipo == TipoCmd::SPRITE)
            o << ",\"clave\":\"" << jsonEscapar(c.clave) << "\",\"sx\":" << c.sx << ",\"sy\":" << c.sy << ",\"sw\":" << c.sw << ",\"sh\":" << c.sh
              << ",\"esp\":" << (c.espejo ? 1 : 0) << ",\"rot\":" << c.rot << ",\"px\":" << c.px << ",\"py\":" << c.py
              << ",\"op\":" << c.opacidad << ",\"adi\":" << (c.aditivo ? 1 : 0);
        if (c.tipo == TipoCmd::POLIGONO) {
            o << ",\"pts\":[";
            for (std::size_t k = 0; k < c.pts.size(); ++k) o << (k ? "," : "") << "[" << c.pts[k].x << "," << c.pts[k].y << "]";
            o << "]";
        }
        o << "}" << (i + 1 < cmds.size() ? ",\n" : "\n");
    }
    o << "]}\n";
    return o.str();
}
