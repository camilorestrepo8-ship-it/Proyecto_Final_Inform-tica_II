#include "Recursos.h"
#include <tuple>
#include "../nucleo/Archivo.h"
#include "../nucleo/Errores.h"
#include "../nucleo/Json.h"
#include "../nucleo/Sonidos.h"

namespace {
bool existe(const std::string& ruta) { return existeArchivo(ruta); }     // acepta tildes y ñ también en Windows
}  // namespace

// Carga todo o nada: cualquier archivo que falte o esté dañado lanza una excepción (ErrorArchivo/ErrorFormato) que
// se atrapa aquí y se convierte en el mensaje que muestra la ventana.
bool Recursos::cargar(const std::string& raiz, std::string* error) {
    try {
        cargarTodo(raiz);
        return true;
    } catch (const ErrorJuego& e) {
        imagenes_.clear(); hojas_.clear();
        if (error) *error = e.what();
        return false;
    }
}

void Recursos::cargarTodo(const std::string& raiz) {
    raiz_ = raiz;
    imagenes_.clear(); hojas_.clear();

    // imágenes sueltas: clave → ruta relativa a assets/
    const std::pair<const char*, const char*> sueltas[] = {
        {"fondo1", "nivel1/fondo_nivel1_completo.png"},
        {"armario", "objetos/armario.png"},          {"candelabro", "objetos/candelabro.png"},
        {"luz_candelabro", "objetos/luz_candelabro.png"}, {"reflector", "objetos/reflector.png"},
        {"haz_reflector", "objetos/haz_reflector.png"},   {"vitrina_espada", "objetos/vitrina_espada.png"},
        {"vitrina_rota", "objetos/vitrina_rota.png"},     {"espada_bolivar", "objetos/espada_bolivar.png"},
        {"llave", "objetos/llave.png"},              {"pasabocas", "objetos/pasabocas.png"},
        {"capa_aluminio", "objetos/capa_aluminio.png"},   {"piedra", "objetos/piedra.png"},
        {"icono_alerta", "objetos/icono_alerta.png"},     {"icono_sospecha", "objetos/icono_sospecha.png"},
        {"ondas_ruido", "objetos/ondas_ruido.png"},
        // Nivel 2: plantillas de tramo, capas de parallax y objetos de la calle
        {"tramo1_balcones", "nivel2/tramo1_balcones.png"},   {"tramo2_cano_tejados", "nivel2/tramo2_cano_tejados.png"},
        {"tramo3_plazuela", "nivel2/tramo3_plazuela.png"},   {"tramo4_obra", "nivel2/tramo4_obra.png"},
        {"tramo5_final", "nivel2/tramo5_final.png"},
        {"capa0_cielo", "nivel2/capa0_cielo.png"},           {"capa1_montanas", "nivel2/capa1_montanas.png"},
        {"capa2_ciudad_lejana", "nivel2/capa2_ciudad_lejana.png"},
        {"barricada", "objetos/barricada.png"},              {"caja", "objetos/caja.png"},
        {"toldo_reposo", "objetos/toldo_reposo.png"},        {"toldo_comprimido", "objetos/toldo_comprimido.png"},
        {"toldo_rebote", "objetos/toldo_rebote.png"},        {"paraguas_abierto", "objetos/paraguas_abierto.png"},
        {"paraguas_cerrado", "objetos/paraguas_cerrado.png"}, {"carro_escape", "objetos/carro_escape.png"},
        {"meta", "objetos/meta.png"},                        {"lata_gas", "objetos/lata_gas.png"},
        {"granada_0", "objetos/granada_0.png"},              {"granada_1", "objetos/granada_1.png"},
        {"bala", "objetos/bala.png"},                        {"nube_gas_0", "objetos/nube_gas_0.png"},
        {"nube_gas_1", "objetos/nube_gas_1.png"},            {"nube_gas_2", "objetos/nube_gas_2.png"},
    };
    for (const auto& s : sueltas) {
        const std::string ruta = raiz + "/" + s.second;
        if (!existe(ruta)) throw ErrorArchivo("la imagen", ruta);
        imagenes_[s.first] = ruta;
    }

    // hojas de sprites: clave → (png, json)
    const std::tuple<const char*, const char*, const char*> hojas[] = {
        {"cartman", "personajes/cartman_spritesheet.png", "json/cartman_spritesheet.json"},
        {"butters", "personajes/butters_spritesheet.png", "json/butters_spritesheet.json"},
        {"cartman_dictador", "personajes/cartman_dictador_spritesheet.png", "json/cartman_dictador_spritesheet.json"},
        {"policia", "personajes/policia_lateral_spritesheet.png", "json/policia_lateral_spritesheet.json"},
        {"soldado", "personajes/soldado_spritesheet.png", "json/soldado_spritesheet.json"},
        {"comandante", "personajes/comandante_spritesheet.png", "json/comandante_spritesheet.json"},
    };
    for (const auto& h : hojas) {
        const std::string png = raiz + "/" + std::get<1>(h), js = raiz + "/" + std::get<2>(h);
        if (!existe(png)) throw ErrorArchivo("la hoja de sprites", png);
        if (!existe(js)) throw ErrorArchivo("el JSON de sprites", js);
        const Json j = Json::leerArchivo(js);                   // ErrorFormato si el JSON está dañado
        if (!j["animaciones"].esObjeto()) throw ErrorFormato(js, "no tiene la lista «animaciones»");
        HojaSprites hs;
        hs.clave = std::get<0>(h);
        hs.anchoCuadro = static_cast<int>(j["frame_width"].num(128));
        hs.altoCuadro = static_cast<int>(j["frame_height"].num(128));
        hs.columnas = static_cast<int>(j["columnas"].num(6));
        hs.piesX = j["pies_x"].num(hs.anchoCuadro / 2.0);
        hs.piesY = j["pies_y"].num(hs.altoCuadro - 6.0);
        const Json& an = j["animaciones"];
        for (const std::string& nombre : an.claves()) {
            Animacion a;
            a.fila = static_cast<int>(an[nombre]["fila"].num(0));
            a.frames = static_cast<int>(an[nombre]["frames"].num(1));
            a.fps = an[nombre]["fps"].num(8);
            hs.anims[nombre] = a;
        }
        imagenes_[hs.clave] = png;
        hojas_[hs.clave] = hs;
    }
    if (!existe(rutaJsonNivel1())) throw ErrorArchivo("el mapa del nivel 1", rutaJsonNivel1());
    if (!existe(rutaJsonNivel2())) throw ErrorArchivo("el mapa del nivel 2", rutaJsonNivel2());
}

std::string Recursos::rutaImagen(const std::string& clave) const {
    auto it = imagenes_.find(clave);
    return it == imagenes_.end() ? std::string() : it->second;
}

const HojaSprites* Recursos::hoja(const std::string& clave) const {
    auto it = hojas_.find(clave);
    return it == hojas_.end() ? nullptr : &it->second;
}

// ---------------------------------------------------------------- sonidos
std::string Recursos::rutaSonido(const char* relativa) const {
    if (!relativa || !*relativa) return "";
    const std::string ruta = raiz_ + "/sonidos/" + relativa;
    return existe(ruta) ? ruta : "";
}

std::vector<std::string> Recursos::sonidosFaltantes() const {
    std::vector<std::string> faltan;
    auto revisar = [&](const char* rel) { if (rel && rutaSonido(rel).empty()) faltan.push_back(rel); };
    for (std::size_t i = 0; i < N_SONIDOS; ++i) revisar(sonidos::archivo(static_cast<Sonido>(i)));
    for (std::size_t i = 0; i < N_BUCLES; ++i) revisar(sonidos::archivo(static_cast<Bucle>(i)));
    for (Musica m : {Musica::MENU, Musica::NIVEL1, Musica::ALARMA, Musica::NIVEL2, Musica::COMANDANTE, Musica::VICTORIA, Musica::DERROTA})
        revisar(sonidos::archivo(m));
    return faltan;
}
