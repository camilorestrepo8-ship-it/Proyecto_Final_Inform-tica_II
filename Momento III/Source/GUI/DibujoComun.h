#pragma once
// =============================================================================================
// Utilidades de dibujo compartidas por los dos niveles y las pantallas (sin Qt): opciones de vista, colores y
// paneles del HUD (ui::), y cómo pegar en pantalla imágenes sueltas y cuadros de hojas de sprites (dib::).
// =============================================================================================
#include <deque>
#include <string>
#include <utility>
#include <vector>
#include "Animador.h"
#include "Dibujo.h"
#include "Recursos.h"
#include "../niveles/EntradaJugador.h"
#include "../niveles/Mapa.h"
#include "../personajes/Jugador.h"

struct OpcionesVista {
    std::string clavePersonaje = "cartman";   // hoja del jugador: cartman | butters | cartman_dictador
    bool mostrarConos = true;                 // F1: conos de visión de los guardias (Nivel 1)
    double pistaRestante = 0.0;               // segundos que queda visible la pista del walkie-talkie (H)
    bool mostrarColisiones = false;           // F2: cajas de colisión (depuración)
};

// Colores, paneles y textos del HUD y de las pantallas (menú, selección, final)
namespace ui {
const Color FONDO_PANEL(12, 14, 28, 205);
const Color BORDE_PANEL(255, 255, 255, 70);
const Color TEXTO(245, 245, 250, 255);
const Color TEXTO_SUAVE(190, 195, 215, 255);
const Color ACENTO(255, 196, 61, 255);
const Color ROJO(235, 64, 52, 255);
const Color VERDE(86, 200, 110, 255);

std::string tiempoMMSS(double seg);
// Parte un texto en líneas de como máximo 'maxCar' caracteres (por palabras).
std::vector<std::string> envolver(const std::string& t, std::size_t maxCar);
void panel(Escena& e, double x, double y, double w, double h);
void barra(Escena& e, double x, double y, double w, double h, double fraccion, Color relleno);
}  // namespace ui

namespace dib {
constexpr double ESCALA_PERSONAJE = 0.82;      // el cuadro de 128 px se dibuja a este tamaño (figura ≈ caja de colisión)

struct Cam { double x = 0, y = 0; };          // esquina superior izquierda de la cámara en el mundo
// Anclas de las imágenes sueltas: (centro x, borde inferior de la figura) dentro de la imagen, en px de la imagen.
struct Ancla { double cx, abajo; };

bool visibleEnPantalla(const Cam& c, double x, double y, double margen = 160.0);
Ancla anclaDe(const std::string& clave);
std::pair<double, double> tamImagen(const std::string& clave);
// Imagen suelta con su «pie» (centro-abajo de la figura) en el punto del mundo p.
Cmd& pegarEnSuelo(Escena& e, const std::string& clave, const Vector2D& p, const Cam& c, double escala);
// Cuadro de una hoja de sprites con los pies en 'pies' (mundo); espejo = mirando a la izquierda.
Cmd& pegarPersonaje(Escena& e, const HojaSprites& h, const CeldaSprite& cel, const Vector2D& pies, const Cam& c, bool espejo,
                    double escala = ESCALA_PERSONAJE);
// Animación del jugador según su estado (idle, walk, run, jump, crouch, climb, throw, hurt).
std::string animacionJugador(const Jugador& j, const HojaSprites& h, double& tiempo, double tMundo);
// Avisos del nivel (arriba al centro) y, si 'pista' no está vacía, el mensaje del walkie-talkie.
void dibujarMensajes(Escena& e, const std::deque<MensajeNivel>& ms, const std::string& pista, double y);
// F2: rectángulos de colisión del mapa y caja del jugador.
void dibujarColisiones(Escena& e, const MapaCuadricula& mapa, const Jugador* j, const Cam& c);
}  // namespace dib
