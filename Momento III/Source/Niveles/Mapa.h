#pragma once
// MAPA Y ESTRUCTURAS DE NIVEL.
// MapaCuadricula carga nivel1_colisiones.json, guarda los rectángulos de colisión exactos (para el movimiento
// pixel a pixel del jugador) y una cuadrícula de 40×40 px (para el BFS de los guardias y la línea de visión).
#include <cmath>
#include <limits>
#include <string>
#include <utility>
#include <vector>
#include "../nucleo/Constantes.h"
#include "../nucleo/Json.h"
#include "../nucleo/Rectangulo.h"
#include "../nucleo/Tipos.h"

struct Colision {                       // rectángulo de colisión del JSON (colisiones[])
    Rectangulo caja;
    TipoTile tipo = TipoTile::VACIO;
    std::string etiqueta;
    bool activa = true;                 // la puerta con llave se desactiva al abrirla
    bool bloqueaGuardias = true;        // la puerta con llave NO estorba a los guardias (ellos tienen llave)
};

struct SalaInfo {                       // una de las 8 salas de 1280×720
    int fila = 0, col = 0;
    std::string nombre;
    Rectangulo area;
    bool oscura = false;                // a oscuras el guardia ve a la mitad de distancia
};

struct ZonaMapa {                       // zonas lógicas: salida_porton, claraboya, escotilla, puerta_principal
    std::string nombre;
    Rectangulo area;
    std::string requiere;               // "espada" en la salida
    std::string conduceA;
};

// Superficie sobre la que se puede estar parado.
struct Soporte {
    bool hay = false;
    double y = 0.0;                     // altura de la superficie (borde superior)
    TipoTile tipo = TipoTile::VACIO;
};

struct Celda {                          // una casilla de 40×40 px
    int fila = 0;
    int col = 0;
    TipoTile tipo = TipoTile::VACIO;
    bool oscura = false;                // el guardia ve a la mitad de distancia en cuartos oscuros
};

class MapaCuadricula {
public:
    // Mapa del Nivel 1: 5120×1440 px = 128 × 36 casillas de 40 px.
    void inicializar(int filas, int cols) {
        filas_ = filas; cols_ = cols;
        celdas_.assign(filas, std::vector<Celda>(cols));
        for (int f = 0; f < filas; ++f)
            for (int c = 0; c < cols; ++c) { celdas_[f][c].fila = f; celdas_[f][c].col = c; }
    }
    bool dentro(int f, int c) const { return f >= 0 && f < filas_ && c >= 0 && c < cols_; }
    void setTipo(int f, int c, TipoTile t) { if (dentro(f, c)) celdas_[f][c].tipo = t; }
    TipoTile tipoEn(int f, int c) const { return dentro(f, c) ? celdas_[f][c].tipo : TipoTile::SOLIDO; }
    std::pair<int, int> aCelda(const Vector2D& p) const {
        return {static_cast<int>(p.y) / tamCelda_, static_cast<int>(p.x) / tamCelda_};
    }
    // Un guardia puede estar en la casilla si es aire o escalera y tiene piso (o escalera) debajo.
    bool esTransitable(int f, int c) const {
        const TipoTile t = tipoEn(f, c);
        if (t == TipoTile::ESCALERA) return true;
        if (t != TipoTile::VACIO) return false;
        const TipoTile abajo = tipoEn(f + 1, c);
        return abajo == TipoTile::SOLIDO || abajo == TipoTile::PLATAFORMA ||
               abajo == TipoTile::ENCERADO || abajo == TipoTile::ESCALERA;
    }
    int filas() const { return filas_; }
    int columnas() const { return cols_; }
    int tamCelda() const { return tamCelda_; }

    // ---------- carga ----------
    bool cargar(const std::string& rutaJson, std::string* error = nullptr);
    bool cargarDesdeJson(const Json& j);
    const Json& datos() const { return datos_; }
    const std::vector<Colision>& getColisiones() const { return colisiones_; }                       // el JSON completo (objetos, rutas, zonas...)
    double anchoPx() const { return ancho_; }
    double altoPx() const { return alto_; }

    // ---------- colisiones exactas ----------
    const std::vector<Colision>& colisiones() const { return colisiones_; }
    Colision* buscarColision(const std::string& etiqueta);
    void setActiva(const std::string& etiqueta, bool activa);
    // Suma un rectángulo de colisión en tiempo de juego (barricadas, toldos del Nivel 2). Afecta a las consultas exactas
    // (soporteBajoPies, chocaSolido…); la cuadrícula de navegación de los guardias no se recalcula.
    void agregarColision(const Colision& c) { colisiones_.push_back(c); }
    // ¿La caja toca agua (caño o zanja del Nivel 2)? Devuelve el primer rectángulo de AGUA que encuentra.
    const Colision* aguaEn(const Rectangulo& caja) const;
    // Superficie más alta que queda DEBAJO de los pies (yPies) en el tramo horizontal [xIzq, xDer]. Las plataformas
    // solo cuentan si los pies están por encima de su borde (se atraviesan desde abajo).
    Soporte soporteBajoPies(double xIzq, double xDer, double yPies, double tolerancia = 3.0) const;
    // ¿La caja choca con algo sólido (SOLIDO o ENCERADO activos)? Devuelve el primero que encuentra.
    const Colision* chocaSolido(const Rectangulo& caja) const;
    const Colision* escaleraEn(double x, double yPies, double margenX = 10.0) const;
    const std::vector<Colision>& escaleras() const { return escaleras_; }

    // ---------- salas y zonas ----------
    const std::vector<SalaInfo>& salas() const { return salas_; }
    const SalaInfo* salaEn(const Vector2D& p) const;
    bool esOscura(const Vector2D& p) const;
    const std::vector<ZonaMapa>& zonas() const { return zonas_; }
    const ZonaMapa* zona(const std::string& nombre) const;

    // ---------- visión y navegación de los guardias ----------
    // ¿Se ven a y b sin muros ni pisos de por medio? (las plataformas y escaleras no tapan la vista)
    bool lineaDeVision(const Vector2D& a, const Vector2D& b) const;
    // BFS sobre celdas con piso (y escaleras). Devuelve los puntos (pies) por donde pasar; vacío si no hay camino.
    std::vector<Vector2D> buscarRuta(const Vector2D& desde, const Vector2D& hasta) const;
    // Punto caminable (pies) más cercano a p, o p mismo si ya lo es. 'hay' indica si encontró uno.
    Vector2D puntoCaminableCercano(const Vector2D& p, bool* hay = nullptr) const;
    // Puntos caminables a menos de 'radio' px de p (para revisar zonas cerca de la última posición vista).
    std::vector<Vector2D> puntosCaminables(const Vector2D& p, double radio, int paso = 2) const;

private:
    struct Nodo { int f = 0, c = 0; bool esc = false; };
    void construirNavegacion();
    bool caminable(int f, int c) const { return dentro(f, c) && !std::isnan(apoyo_[idx(f, c)]); }
    bool hayEscalera(int f, int c) const { return dentro(f, c) && escaleraX_[idx(f, c)] >= 0.0; }
    std::size_t idx(int f, int c) const { return static_cast<std::size_t>(f) * static_cast<std::size_t>(cols_) + static_cast<std::size_t>(c); }
    bool nodoCercano(const Vector2D& p, Nodo& out) const;
    Vector2D posicionNodo(const Nodo& n) const;

    Json datos_;
    double ancho_ = 0.0, alto_ = 0.0;
    std::vector<Colision> colisiones_;
    std::vector<Colision> escaleras_;
    std::vector<SalaInfo> salas_;
    std::vector<ZonaMapa> zonas_;
    std::vector<double> apoyo_;          // y del piso de cada celda (NaN = no se puede estar parado)
    std::vector<double> escaleraX_;      // x del centro de la escalera en esa celda (−1 = no hay)

    std::vector<std::vector<Celda>> celdas_;
    int tamCelda_ = Const::TAM_TILE;
    int filas_ = 0;
    int cols_ = 0;
};

struct Tramo {                          // pedazo de calle de 1280×720 del Nivel 2
    double inicioX = 0.0;
    double ancho = 1280.0;
    int plantilla = 0;                  // 0 balcones, 1 caño y tejados, 2 plazuela, 3 obra, 4 final
    std::string archivo;                // imagen de la plantilla (assets/nivel2/<archivo>.png)
    std::string nombre;                 // "Calle de los balcones"…
    std::vector<Colision> colisiones;
    int numToldos = 0;
    int numSoldados = 0;
};

struct CapaParallax {                   // capa de fondo que se mueve a distinta velocidad
    std::string imagen;
    double factor = 0.0;                // 0,1 cielo · 0,25 montañas · 0,5 ciudad
    double desplazamiento = 0.0;
};
