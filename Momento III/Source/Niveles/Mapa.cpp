#include "Mapa.h"
#include "../nucleo/Errores.h"
#include <algorithm>
#include <cmath>
#include <deque>

namespace {
TipoTile tipoDesdeTexto(const std::string& t) {
    if (t == "SOLIDO") return TipoTile::SOLIDO;
    if (t == "PLATAFORMA") return TipoTile::PLATAFORMA;
    if (t == "ESCALERA") return TipoTile::ESCALERA;
    if (t == "ENCERADO") return TipoTile::ENCERADO;
    if (t == "AGUA") return TipoTile::AGUA;
    return TipoTile::VACIO;
}
bool esPiso(TipoTile t) { return t == TipoTile::SOLIDO || t == TipoTile::ENCERADO; }
double solape(double a0, double a1, double b0, double b1) { return std::min(a1, b1) - std::max(a0, b0); }
}  // namespace

bool MapaCuadricula::cargar(const std::string& ruta, std::string* error) {
    try {
        const Json j = Json::leerArchivo(ruta);                       // ErrorArchivo / ErrorFormato
        if (!j.esObjeto() || !j["colisiones"].esArreglo()) throw ErrorFormato(ruta, "falta la lista «colisiones»");
        return cargarDesdeJson(j);
    } catch (const ErrorJuego& e) {
        if (error) *error = e.what();
        return false;
    }
}

bool MapaCuadricula::cargarDesdeJson(const Json& j) {
    if (!j.esObjeto()) return false;
    datos_ = j;
    ancho_ = j["ancho"].num(5120);
    alto_ = j["alto"].num(1440);
    tamCelda_ = j["tam_tile"].entero(Const::TAM_TILE);
    colisiones_.clear(); escaleras_.clear(); salas_.clear(); zonas_.clear();

    const Json& cs = j["colisiones"];
    for (std::size_t i = 0; i < cs.tam(); ++i) {
        const Json& e = cs[i];
        Colision c;
        c.caja = Rectangulo(e["x"].num(), e["y"].num(), e["w"].num(), e["h"].num());
        c.tipo = tipoDesdeTexto(e["tipo"].texto());
        c.etiqueta = e["etiqueta"].texto();
        if (c.etiqueta == "puerta con llave") c.bloqueaGuardias = false;
        // Obstáculos bajos (fuente, macetas): el jugador los salta; los guardias los rodean/pasan por detrás.
        if (c.tipo == TipoTile::SOLIDO && c.caja.alto <= 70.0 && c.caja.ancho <= 320.0) c.bloqueaGuardias = false;
        if (c.tipo == TipoTile::ESCALERA) escaleras_.push_back(c);
        colisiones_.push_back(c);
    }
    const Json& ss = j["salas"];
    for (std::size_t i = 0; i < ss.tam(); ++i) {
        const Json& e = ss[i];
        SalaInfo s;
        s.fila = e["fila"].entero(); s.col = e["col"].entero();
        s.nombre = e["nombre"].texto();
        s.area = Rectangulo(e["x"].num(), e["y"].num(), e["w"].num(), e["h"].num());
        s.oscura = e.tiene("oscura") ? e["oscura"].booleano() : (s.col >= 2);   // las salas interiores están a oscuras
        salas_.push_back(s);
    }
    const Json& zs = j["zonas"];
    for (std::size_t i = 0; i < zs.tam(); ++i) {
        const Json& e = zs[i];
        ZonaMapa z;
        z.nombre = e["nombre"].texto();
        z.area = Rectangulo(e["x"].num(), e["y"].num(), e["w"].num(), e["h"].num());
        z.requiere = e["requiere"].texto();
        z.conduceA = e["conduce_a"].texto();
        zonas_.push_back(z);
    }

    // cuadrícula de tipos (para consultas por celda)
    const int filas = static_cast<int>(std::ceil(alto_ / tamCelda_));
    const int cols = static_cast<int>(std::ceil(ancho_ / tamCelda_));
    inicializar(filas, cols);
    auto prioridad = [](TipoTile t) {
        switch (t) { case TipoTile::SOLIDO: return 4; case TipoTile::ENCERADO: return 3; case TipoTile::ESCALERA: return 2;
                     case TipoTile::PLATAFORMA: return 1; default: return 0; }
    };
    for (const Colision& c : colisiones_) {
        const int f0 = std::max(0, static_cast<int>(c.caja.y) / tamCelda_);
        const int f1 = std::min(filas - 1, static_cast<int>(c.caja.abajo() - 1e-6) / tamCelda_);
        const int c0 = std::max(0, static_cast<int>(c.caja.x) / tamCelda_);
        const int c1 = std::min(cols - 1, static_cast<int>(c.caja.derecha() - 1e-6) / tamCelda_);
        for (int f = f0; f <= f1; ++f)
            for (int cc = c0; cc <= c1; ++cc) {
                const double oy = solape(c.caja.y, c.caja.abajo(), f * tamCelda_, (f + 1) * tamCelda_);
                const double ox = solape(c.caja.x, c.caja.derecha(), cc * tamCelda_, (cc + 1) * tamCelda_);
                if (oy < std::min(8.0, c.caja.alto) || ox < std::min(8.0, c.caja.ancho)) continue;
                if (prioridad(c.tipo) > prioridad(tipoEn(f, cc)) || !dentro(f, cc)) setTipo(f, cc, c.tipo);
            }
    }
    construirNavegacion();
    return true;
}

Colision* MapaCuadricula::buscarColision(const std::string& etiqueta) {
    for (auto& c : colisiones_) if (c.etiqueta == etiqueta) return &c;
    return nullptr;
}

void MapaCuadricula::setActiva(const std::string& etiqueta, bool activa) {
    for (auto& c : colisiones_) if (c.etiqueta == etiqueta) c.activa = activa;
}

Soporte MapaCuadricula::soporteBajoPies(double xIzq, double xDer, double yPies, double tol) const {
    Soporte mejor;
    for (const Colision& c : colisiones_) {
        if (!c.activa) continue;
        if (c.tipo != TipoTile::SOLIDO && c.tipo != TipoTile::ENCERADO && c.tipo != TipoTile::PLATAFORMA) continue;
        if (c.caja.x >= xDer || c.caja.derecha() <= xIzq) continue;
        if (c.caja.y < yPies - tol) continue;                 // está por encima de los pies: no sirve de piso
        if (!mejor.hay || c.caja.y < mejor.y) { mejor.hay = true; mejor.y = c.caja.y; mejor.tipo = c.tipo; }
    }
    return mejor;
}

const Colision* MapaCuadricula::chocaSolido(const Rectangulo& caja) const {
    for (const Colision& c : colisiones_)
        if (c.activa && esPiso(c.tipo) && c.caja.intersecta(caja)) return &c;
    return nullptr;
}

const Colision* MapaCuadricula::aguaEn(const Rectangulo& caja) const {
    for (const Colision& c : colisiones_)
        if (c.activa && c.tipo == TipoTile::AGUA && c.caja.intersecta(caja)) return &c;
    return nullptr;
}

const Colision* MapaCuadricula::escaleraEn(double x, double yPies, double margenX) const {
    for (const Colision& c : escaleras_)
        if (c.activa && x >= c.caja.x - margenX && x <= c.caja.derecha() + margenX &&
            yPies >= c.caja.y - 6.0 && yPies <= c.caja.abajo() + 4.0)
            return &c;
    return nullptr;
}

const SalaInfo* MapaCuadricula::salaEn(const Vector2D& p) const {
    for (const SalaInfo& s : salas_) if (s.area.contiene(p)) return &s;
    return nullptr;
}

bool MapaCuadricula::esOscura(const Vector2D& p) const {
    const SalaInfo* s = salaEn(p);
    return s && s->oscura;
}

const ZonaMapa* MapaCuadricula::zona(const std::string& nombre) const {
    for (const ZonaMapa& z : zonas_) if (z.nombre == nombre) return &z;
    return nullptr;
}

// ---------------------------------------------------------------- línea de visión
namespace {
// Recorte de Liang–Barsky: ¿el segmento a-b cruza el interior del rectángulo?
bool segmentoCruza(const Vector2D& a, const Vector2D& b, const Rectangulo& r) {
    double t0 = 0.0, t1 = 1.0;
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double p[4] = {-dx, dx, -dy, dy};
    const double q[4] = {a.x - r.x, r.derecha() - a.x, a.y - r.y, r.abajo() - a.y};
    for (int i = 0; i < 4; ++i) {
        if (std::fabs(p[i]) < 1e-12) { if (q[i] <= 0.0) return false; continue; }   // paralelo y fuera/borde
        const double t = q[i] / p[i];
        if (p[i] < 0.0) { if (t > t1) return false; t0 = std::max(t0, t); }
        else { if (t < t0) return false; t1 = std::min(t1, t); }
    }
    return t1 - t0 > 1e-9;
}
}  // namespace

bool MapaCuadricula::lineaDeVision(const Vector2D& a, const Vector2D& b) const {
    for (const Colision& c : colisiones_)
        if (c.activa && esPiso(c.tipo) && segmentoCruza(a, b, c.caja)) return false;
    return true;
}

// ---------------------------------------------------------------- navegación (BFS)
void MapaCuadricula::construirNavegacion() {
    const std::size_t n = static_cast<std::size_t>(filas_) * static_cast<std::size_t>(cols_);
    apoyo_.assign(n, std::numeric_limits<double>::quiet_NaN());
    escaleraX_.assign(n, -1.0);
    const double T = tamCelda_;

    for (int f = 0; f < filas_; ++f)
        for (int c = 0; c < cols_; ++c) {
            for (const Colision& s : colisiones_) {
                if (s.tipo != TipoTile::SOLIDO && s.tipo != TipoTile::ENCERADO && s.tipo != TipoTile::PLATAFORMA) continue;
                if (!s.bloqueaGuardias) continue;
                if (solape(s.caja.x, s.caja.derecha(), c * T, (c + 1) * T) < 10.0) continue;
                const double top = s.caja.y;
                if (!(top > f * T && top <= (f + 1) * T)) continue;
                // espacio libre para un cuerpo de ~88 px de alto sobre ese piso
                const Rectangulo cuerpo(c * T + 8.0, top - 88.0, 24.0, 87.0);
                bool libre = true;
                for (const Colision& o : colisiones_)
                    if (o.bloqueaGuardias && esPiso(o.tipo) && o.caja.intersecta(cuerpo)) { libre = false; break; }
                if (!libre) continue;
                double& a = apoyo_[idx(f, c)];
                if (std::isnan(a) || top < a) a = top;
            }
            for (const Colision& e : escaleras_)
                if (solape(e.caja.x, e.caja.derecha(), c * T, (c + 1) * T) >= 10.0 &&
                    solape(e.caja.y, e.caja.abajo(), f * T, (f + 1) * T) >= 20.0)
                    escaleraX_[idx(f, c)] = e.caja.x + e.caja.ancho / 2.0;
        }
}

Vector2D MapaCuadricula::posicionNodo(const Nodo& n) const {
    if (n.esc) return {escaleraX_[idx(n.f, n.c)], (n.f + 1) * static_cast<double>(tamCelda_)};
    return {n.c * static_cast<double>(tamCelda_) + tamCelda_ / 2.0, apoyo_[idx(n.f, n.c)]};
}

bool MapaCuadricula::nodoCercano(const Vector2D& p, Nodo& out) const {
    const int f0 = static_cast<int>(std::floor((p.y - 1.0) / tamCelda_));
    const int c0 = static_cast<int>(std::floor(p.x / tamCelda_));
    double mejor = 1e18;
    bool hay = false;
    for (int r = 0; r <= 5 && !hay; ++r)                      // anillos crecientes de celdas
        for (int f = f0 - r; f <= f0 + r; ++f)
            for (int c = c0 - r; c <= c0 + r; ++c) {
                if (std::max(std::abs(f - f0), std::abs(c - c0)) != r) continue;
                if (caminable(f, c)) {
                    const double d = Vector2D(c * tamCelda_ + tamCelda_ / 2.0, apoyo_[idx(f, c)]).distancia(p);
                    if (d < mejor) { mejor = d; out = Nodo{f, c, false}; hay = true; }
                }
                if (hayEscalera(f, c)) {
                    const double d = Vector2D(escaleraX_[idx(f, c)], (f + 1) * static_cast<double>(tamCelda_)).distancia(p) + 6.0;
                    if (d < mejor) { mejor = d; out = Nodo{f, c, true}; hay = true; }
                }
            }
    return hay;
}

Vector2D MapaCuadricula::puntoCaminableCercano(const Vector2D& p, bool* hay) const {
    Nodo n;
    const bool ok = nodoCercano(p, n);
    if (hay) *hay = ok;
    return ok ? posicionNodo(n) : p;
}

std::vector<Vector2D> MapaCuadricula::puntosCaminables(const Vector2D& p, double radio, int paso) const {
    std::vector<Vector2D> res;
    const int rc = static_cast<int>(radio / tamCelda_) + 1;
    const int f0 = static_cast<int>(std::floor((p.y - 1.0) / tamCelda_));
    const int c0 = static_cast<int>(std::floor(p.x / tamCelda_));
    for (int f = f0 - 4; f <= f0 + 4; ++f)
        for (int c = c0 - rc; c <= c0 + rc; c += std::max(1, paso)) {
            if (!caminable(f, c)) continue;
            const Vector2D q(c * tamCelda_ + tamCelda_ / 2.0, apoyo_[idx(f, c)]);
            if (q.distancia(p) <= radio) res.push_back(q);
        }
    return res;
}

std::vector<Vector2D> MapaCuadricula::buscarRuta(const Vector2D& desde, const Vector2D& hasta) const {
    std::vector<Vector2D> ruta;
    if (filas_ == 0) return ruta;
    Nodo ini, fin;
    if (!nodoCercano(desde, ini) || !nodoCercano(hasta, fin)) return ruta;

    auto id = [&](const Nodo& n) { return idx(n.f, n.c) * 2 + (n.esc ? 1 : 0); };
    const std::size_t total = static_cast<std::size_t>(filas_) * static_cast<std::size_t>(cols_) * 2;
    std::vector<long long> previo(total, -2);
    std::deque<Nodo> cola;
    previo[id(ini)] = -1;
    cola.push_back(ini);
    bool llego = false;

    auto visitar = [&](const Nodo& desdeN, const Nodo& n) {
        if (previo[id(n)] != -2) return;
        previo[id(n)] = static_cast<long long>(id(desdeN));
        cola.push_back(n);
    };
    while (!cola.empty()) {
        const Nodo u = cola.front(); cola.pop_front();
        if (u.f == fin.f && u.c == fin.c && u.esc == fin.esc) { llego = true; break; }
        if (!u.esc) {
            for (int dc = -1; dc <= 1; dc += 2) {
                const int c = u.c + dc;
                if (caminable(u.f, c) && std::fabs(apoyo_[idx(u.f, c)] - apoyo_[idx(u.f, u.c)]) <= 6.0) visitar(u, Nodo{u.f, c, false});
            }
            for (int dc = -1; dc <= 1; ++dc)
                if (hayEscalera(u.f, u.c + dc)) visitar(u, Nodo{u.f, u.c + dc, true});
        } else {
            if (hayEscalera(u.f - 1, u.c)) visitar(u, Nodo{u.f - 1, u.c, true});
            if (hayEscalera(u.f + 1, u.c)) visitar(u, Nodo{u.f + 1, u.c, true});
            for (int dc = -1; dc <= 1; ++dc)
                if (caminable(u.f, u.c + dc)) visitar(u, Nodo{u.f, u.c + dc, false});
        }
    }
    if (!llego) return ruta;

    std::vector<Nodo> camino;
    for (long long k = static_cast<long long>(id(fin)); k != -1; k = previo[static_cast<std::size_t>(k)]) {
        const std::size_t kk = static_cast<std::size_t>(k);
        const bool esc = (kk % 2) == 1;
        const std::size_t celda = kk / 2;
        camino.push_back(Nodo{static_cast<int>(celda / static_cast<std::size_t>(cols_)), static_cast<int>(celda % static_cast<std::size_t>(cols_)), esc});
    }
    std::reverse(camino.begin(), camino.end());

    // puntos (pies); se funden los tramos horizontales consecutivos del mismo piso
    for (std::size_t i = 0; i < camino.size(); ++i) {
        const Vector2D p = posicionNodo(camino[i]);
        if (i > 0 && i + 1 < camino.size()) {
            const Vector2D a = ruta.back(), b = posicionNodo(camino[i + 1]);
            if (std::fabs(a.y - p.y) < 1.0 && std::fabs(p.y - b.y) < 1.0 && !camino[i].esc && !camino[i - 1].esc && !camino[i + 1].esc)
                continue;
        }
        ruta.push_back(p);
    }
    return ruta;
}
