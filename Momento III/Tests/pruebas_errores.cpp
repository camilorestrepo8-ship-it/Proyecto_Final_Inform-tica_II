// Pruebas de las excepciones (archivos que faltan o están dañados, valores físicos imposibles) y de la dificultad
// configurable del Nivel 1 (Fácil / Normal / Difícil). Sin Qt. Salida: 0 si todo pasa, 1 si algo falla.
// Uso: pruebas_errores [carpeta_assets]
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

#include "agente/AgenteInteligente.h"
#include "agente/PerfilDificultad.h"
#include "fisica/CaidaConArrastre.h"
#include "fisica/MasaResorte.h"
#include "fisica/PenduloAmortiguado.h"
#include "gui/Recursos.h"
#include "juego/Aplicacion.h"
#include "niveles/Mapa.h"
#include "niveles/NivelHuida.h"
#include "niveles/NivelInfiltracion.h"
#include "nucleo/Errores.h"
#include "nucleo/Json.h"
#include "personajes/Butters.h"
#include "personajes/Cartman.h"
#include "personajes/Policia.h"

#ifndef ASSETS_DIR
#define ASSETS_DIR "assets"
#endif

namespace fs = std::filesystem;

static int g_fallos = 0, g_checks = 0;
static std::string g_seccion;
static std::string g_assets = ASSETS_DIR;
#define CHECK(cond)                                                                                    \
    do {                                                                                               \
        ++g_checks;                                                                                    \
        if (!(cond)) { ++g_fallos; std::cout << "  FALLA [" << g_seccion << "] línea " << __LINE__ << ": " #cond "\n"; } \
    } while (0)

static void seccion(const std::string& nombre, const std::function<void()>& f) {
    g_seccion = nombre;
    const int antes = g_fallos;
    f();
    std::cout << (g_fallos == antes ? "  ok   " : "  MAL  ") << nombre << "\n";
}

static bool contiene(const std::string& s, const std::string& sub) { return s.find(sub) != std::string::npos; }

// ¿la función lanza exactamente una excepción del tipo E? Devuelve el mensaje en 'msg'.
template <class E>
static bool lanza(const std::function<void()>& f, std::string* msg = nullptr) {
    try { f(); } catch (const E& e) { if (msg) *msg = e.what(); return true; } catch (...) { return false; }
    return false;
}

static fs::path carpetaTemporal(const std::string& nombre) {
    fs::path p = fs::temp_directory_path() / ("espada_pruebas_" + nombre);
    fs::remove_all(p);
    fs::create_directories(p);
    return p;
}
static void escribir(const fs::path& p, const std::string& texto) { std::ofstream(p, std::ios::binary) << texto; }
static std::string leerTexto(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
// Copia el JSON de un nivel cambiando un texto (p. ej. la longitud del candelabro).
static fs::path jsonAlterado(const std::string& nivel, const std::string& de, const std::string& a, const fs::path& dir) {
    std::string t = leerTexto(g_assets + "/json/" + nivel + "_colisiones.json");
    const auto i = t.find(de);
    if (i != std::string::npos) t.replace(i, de.size(), a);
    const fs::path destino = dir / (nivel + "_colisiones.json");
    escribir(destino, t);
    return destino;
}

// ---------------------------------------------------------------------------------------------------
static void pruebasJerarquia() {
    seccion("Jerarquía: todas son ErrorJuego y std::runtime_error, con mensajes claros", [] {
        const ErrorArchivo a("la imagen", "assets/x.png");
        CHECK(std::string(a.what()) == "Falta la imagen: assets/x.png");
        CHECK(a.ruta() == "assets/x.png");
        CHECK(lanza<ErrorJuego>([] { throw ErrorArchivo("el mapa", "m.json"); }));
        CHECK(lanza<std::runtime_error>([] { throw ErrorFormato("m.json", "coma de más"); }));
        CHECK(lanza<std::exception>([] { throw ErrorParametro("masa 0"); }));
        CHECK(!lanza<ErrorArchivo>([] { throw ErrorParametro("otra cosa"); }));   // cada tipo se atrapa por separado
    });
}

static void pruebasJson() {
    seccion("Json: archivo inexistente → ErrorArchivo; texto roto → ErrorFormato", [] {
        std::string m;
        CHECK(lanza<ErrorArchivo>([] { Json::leerArchivo("/no/existe/nivel.json"); }, &m));
        CHECK(contiene(m, "/no/existe/nivel.json"));
        CHECK(lanza<ErrorFormato>([] { Json::leer("{\"a\": [1, 2,, 3]}", "prueba.json"); }, &m));
        CHECK(contiene(m, "prueba.json"));
        CHECK(!lanza<ErrorJuego>([] { Json::leer("{\"a\": [1, 2, 3]}"); }));   // un JSON válido no lanza
    });
    seccion("Json: las versiones sin excepción devuelven NULO y el mensaje", [] {
        std::string err;
        CHECK(Json::parsear("{\"a\":", &err).esNulo() && !err.empty());
        err.clear();
        CHECK(Json::desdeArchivo("/no/existe.json", &err).esNulo() && contiene(err, "Falta"));
        err.clear();
        CHECK(Json::parsear("{\"a\":1}", &err)["a"].num() == 1.0 && err.empty());
    });
}

static void pruebasFisica() {
    seccion("Física: valores imposibles lanzan ErrorParametro", [] {
        std::string m;
        CHECK(lanza<ErrorParametro>([] { MasaResorte r(0.0, 10.0); }, &m) && contiene(m, "rigidez"));
        CHECK(lanza<ErrorParametro>([] { MasaResorte r(1800.0, -1.0); }));
        CHECK(lanza<ErrorParametro>([] { MasaResorte r(1800.0, 40.0, 0.0); }));
        CHECK(lanza<ErrorParametro>([] { CaidaConArrastre c(0.0, 1.0); }, &m) && contiene(m, "arrastre"));
        CHECK(lanza<ErrorParametro>([] { CaidaConArrastre c(2.0, -1.0); }));
        CHECK(lanza<ErrorParametro>([] { PenduloAmortiguado p(0.0, 0.1); }, &m) && contiene(m, "longitud"));
        // los valores reales del juego no lanzan
        CHECK(!lanza<ErrorJuego>([] { MasaResorte r(1800.0, 40.0, 1.4); CaidaConArrastre c(2.0, 0.8); PenduloAmortiguado p(160.0, 0.14); }));
    });
}

static void pruebasCargas() {
    seccion("Mapa: falta el archivo o la lista «colisiones» → false con el motivo", [] {
        const fs::path dir = carpetaTemporal("mapa");
        MapaCuadricula m;
        std::string err;
        CHECK(!m.cargar((dir / "no_esta.json").string(), &err) && contiene(err, "Falta"));
        escribir(dir / "sin_colisiones.json", "{\"ancho\": 100, \"alto\": 100}");
        err.clear();
        CHECK(!m.cargar((dir / "sin_colisiones.json").string(), &err) && contiene(err, "colisiones"));
        escribir(dir / "roto.json", "{\"colisiones\": [");
        err.clear();
        CHECK(!m.cargar((dir / "roto.json").string(), &err) && contiene(err, "formato"));
        err.clear();
        CHECK(m.cargar(g_assets + "/json/nivel1_colisiones.json", &err) && err.empty());
    });
    seccion("Niveles: un candelabro sin cuerda o un toldo sin resorte en el JSON no cargan", [] {
        const fs::path dir = carpetaTemporal("niveles");
        const fs::path j1 = jsonAlterado("nivel1", "\"longitud\": 160", "\"longitud\": 0", dir);
        MemoriaAgente mem;
        NivelInfiltracion n1;
        std::string err;
        CHECK(!n1.inicializar(j1.string(), std::make_unique<Cartman>(Vector2D(0, 0)), &mem, &err));
        CHECK(contiene(err, "Nivel 1") && contiene(err, "longitud"));
        const fs::path j2 = jsonAlterado("nivel2", "\"k\": 1800", "\"k\": 0", dir);
        NivelHuida n2;
        err.clear();
        CHECK(!n2.inicializar(j2.string(), std::make_unique<Butters>(Vector2D(0, 0)), &err));
        CHECK(contiene(err, "Nivel 2") && contiene(err, "rigidez"));
    });
    seccion("Recursos: carpeta sin imágenes → false con «Falta la imagen»", [] {
        const fs::path dir = carpetaTemporal("recursos");
        Recursos r;
        std::string err;
        CHECK(!r.cargar(dir.string(), &err) && contiene(err, "Falta"));
        err.clear();
        CHECK(r.cargar(g_assets, &err) && err.empty());
    });
    seccion("Aplicación: si el nivel no carga vuelve al menú y muestra el motivo", [] {
        // copia de assets hecha con enlaces, salvo el JSON del nivel 1 (con el candelabro dañado)
        const fs::path raiz = carpetaTemporal("app");
        for (const auto& e : fs::directory_iterator(g_assets))
            if (e.path().filename() != "json") fs::create_directory_symlink(fs::absolute(e.path()), raiz / e.path().filename());
        fs::create_directories(raiz / "json");
        for (const auto& e : fs::directory_iterator(fs::path(g_assets) / "json"))
            if (e.path().filename() != "nivel1_colisiones.json") fs::create_symlink(fs::absolute(e.path()), raiz / "json" / e.path().filename());
        jsonAlterado("nivel1", "\"longitud\": 160", "\"longitud\": -5", raiz / "json");
        Aplicacion app(raiz.string(), "");
        std::string err;
        CHECK(app.iniciar(&err));                                  // los recursos están; el problema es el contenido
        app.teclaPresionada(Tecla::ACEPTAR); app.teclaSoltada(Tecla::ACEPTAR);   // Jugar
        app.teclaPresionada(Tecla::ACEPTAR); app.teclaSoltada(Tecla::ACEPTAR);   // Empezar
        app.actualizar(1.0 / 60);
        CHECK(app.estado() == EstadoJuego::MENU);
        CHECK(contiene(app.errorCarga(), "longitud"));
        fs::remove_all(raiz);
    });
}

// ---------------------------------------------------------------------------------------------------
static void pruebasDificultad() {
    seccion("Dificultad: los tres perfiles van de más fácil a más difícil", [] {
        const PerfilDificultad f = PerfilDificultad::de(Dificultad::FACIL);
        const PerfilDificultad n = PerfilDificultad::de(Dificultad::NORMAL);
        const PerfilDificultad d = PerfilDificultad::de(Dificultad::DIFICIL);
        CHECK(f.alcanceVision < n.alcanceVision && n.alcanceVision < d.alcanceVision);       // ven más lejos
        CHECK(f.anguloVisionGrados < n.anguloVisionGrados && n.anguloVisionGrados < d.anguloVisionGrados);
        CHECK(f.umbralAuditivo > n.umbralAuditivo && n.umbralAuditivo > d.umbralAuditivo);   // oyen más
        CHECK(f.umbralPerseguir > n.umbralPerseguir && n.umbralPerseguir > d.umbralPerseguir); // deciden antes
        CHECK(f.velPersecucion < n.velPersecucion && n.velPersecucion < d.velPersecucion);
        CHECK(f.zonasDeBusqueda < d.zonasDeBusqueda);
        CHECK(f.eta < n.eta && n.eta < d.eta);                                               // aprenden más rápido
        CHECK(f.factorOlvido > d.factorOlvido);                                               // y olvidan menos
        CHECK(std::string(PerfilDificultad::nombre(Dificultad::DIFICIL)) == "Difícil");
    });
    seccion("Dificultad: el perfil Normal deja a los guardias como en el diseño original", [] {
        AgenteInteligente base, conPerfil;
        PerfilDificultad::de(Dificultad::NORMAL).aplicar(conPerfil);
        CHECK(std::abs(base.percepcion.alcanceVision - conPerfil.percepcion.alcanceVision) < 1e-9);
        CHECK(std::abs(base.percepcion.anguloVision - conPerfil.percepcion.anguloVision) < 1e-9);
        CHECK(std::abs(base.razonamiento.umbralPerseguir - conPerfil.razonamiento.umbralPerseguir) < 1e-9);
        CHECK(std::abs(base.accion.velPersecucion - conPerfil.accion.velPersecucion) < 1e-9);
        CHECK(std::abs(base.aprendizaje.eta - conPerfil.aprendizaje.eta) < 1e-9);
    });
    seccion("Dificultad: cambia a todos los guardias del nivel, también en caliente", [] {
        MemoriaAgente mem;
        NivelInfiltracion n;
        std::string err;
        CHECK(n.inicializar(g_assets + "/json/nivel1_colisiones.json", std::make_unique<Cartman>(Vector2D(0, 0)), &mem, &err));
        CHECK(n.getDificultad() == Dificultad::NORMAL && !n.guardias().empty());
        n.setDificultad(Dificultad::DIFICIL);
        for (const Policia* g : n.guardias()) {
            CHECK(std::abs(g->getAgente()->percepcion.alcanceVision - 195.0) < 1e-9);
            CHECK(std::abs(g->getAgente()->aprendizaje.eta - 0.4) < 1e-9);
        }
        n.setDificultad(Dificultad::FACIL);
        for (const Policia* g : n.guardias()) CHECK(std::abs(g->getAgente()->percepcion.alcanceVision - 125.0) < 1e-9);
    });
    seccion("Dificultad: en Difícil una piedra-trampa les enseña más que en Fácil", [] {
        auto tras = [](Dificultad d) {
            MemoriaAgente mem;
            AgenteInteligente a;
            PerfilDificultad::de(d).aplicar(a);
            a.aprendizaje.memoria = &mem;
            const double antes = mem.pDistraccion;
            Interaccion i;
            i.estimulo.tipo = TipoEstimulo::AUDITIVO;
            i.resultado.terminada = true;
            i.resultado.jugadorEncontrado = false;            // fue a mirar y no había nadie: era una distracción
            a.aprendizaje.aprender(i, nullptr, true);
            return mem.pDistraccion - antes;
        };
        const double facil = tras(Dificultad::FACIL), dificil = tras(Dificultad::DIFICIL);
        CHECK(facil > 0.0 && dificil > 0.0);
        CHECK(dificil > 2.0 * facil);
    });
    seccion("Dificultad: se elige en la selección (↑/↓ y clic) y llega al nivel", [] {
        Aplicacion app(g_assets, "");
        CHECK(app.iniciar());
        auto pulsar = [&](Tecla t) { app.teclaPresionada(t); app.teclaSoltada(t); };
        pulsar(Tecla::ACEPTAR);                                    // Jugar → selección
        CHECK(app.estado() == EstadoJuego::SELECCION);
        CHECK(app.gestor().getDificultad() == Dificultad::NORMAL);
        pulsar(Tecla::ARRIBA);
        CHECK(app.gestor().getDificultad() == Dificultad::DIFICIL);
        pulsar(Tecla::ARRIBA);                                     // con flechas no da la vuelta
        CHECK(app.gestor().getDificultad() == Dificultad::DIFICIL);
        pulsar(Tecla::ABAJO); pulsar(Tecla::ABAJO); pulsar(Tecla::ABAJO);
        CHECK(app.gestor().getDificultad() == Dificultad::FACIL);
        pulsar(Tecla::ACEPTAR);                                    // Empezar
        app.actualizar(1.0 / 60);
        CHECK(app.estado() == EstadoJuego::JUGANDO && app.nivel() != nullptr);
        if (app.nivel()) CHECK(app.nivel()->getDificultad() == Dificultad::FACIL);
        CHECK(app.errorCarga().empty());
    });
}

int main(int argc, char** argv) {
    if (argc > 1) g_assets = argv[1];
    std::cout << "Pruebas de excepciones y dificultad (assets: " << g_assets << ")\n";
    pruebasJerarquia();
    pruebasJson();
    pruebasFisica();
    pruebasCargas();
    pruebasDificultad();
    std::cout << (g_fallos == 0 ? "TODO OK" : "HAY FALLOS") << " — " << (g_checks - g_fallos) << "/" << g_checks << " comprobaciones\n";
    return g_fallos == 0 ? 0 : 1;
}
