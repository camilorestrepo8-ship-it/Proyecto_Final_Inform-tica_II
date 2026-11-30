#include "Json.h"
#include "Errores.h"
#include <cctype>
#include <cstdlib>
#include <fstream>
#include "Archivo.h"
#include <sstream>

class AnalizadorJson {
public:
    explicit AnalizadorJson(const std::string& t) : s(t) {}

    bool analizar(Json& out, std::string* error) {
        saltar();
        if (!valor(out)) { if (error) *error = "JSON inválido cerca de la posición " + std::to_string(i); return false; }
        saltar();
        if (i != s.size()) { if (error) *error = "texto sobrante después del JSON"; return false; }
        return true;
    }

private:
    const std::string& s;
    std::size_t i = 0;

    void saltar() { while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i; }
    bool lit(const char* p) {
        std::size_t n = std::char_traits<char>::length(p);
        if (s.compare(i, n, p) == 0) { i += n; return true; }
        return false;
    }

    bool valor(Json& v) {
        if (i >= s.size()) return false;
        const char c = s[i];
        if (c == '{') return objeto(v);
        if (c == '[') return arreglo(v);
        if (c == '"') { v.tipo_ = Json::Tipo::TEXTO; return cadena(v.texto_); }
        if (lit("true")) { v.tipo_ = Json::Tipo::BOOL; v.bool_ = true; return true; }
        if (lit("false")) { v.tipo_ = Json::Tipo::BOOL; v.bool_ = false; return true; }
        if (lit("null")) { v.tipo_ = Json::Tipo::NULO; return true; }
        return numero(v);
    }

    bool numero(Json& v) {
        const char* ini = s.c_str() + i;
        char* fin = nullptr;
        const double d = std::strtod(ini, &fin);
        if (fin == ini) return false;
        i += static_cast<std::size_t>(fin - ini);
        v.tipo_ = Json::Tipo::NUMERO;
        v.numero_ = d;
        return true;
    }

    bool cadena(std::string& out) {
        ++i;                                   // comilla de apertura
        out.clear();
        while (i < s.size() && s[i] != '"') {
            char c = s[i++];
            if (c == '\\' && i < s.size()) {
                const char e = s[i++];
                switch (e) {
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'r': out += '\r'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'u': {                // \uXXXX -> UTF-8
                        if (i + 4 > s.size()) return false;
                        const unsigned cp = static_cast<unsigned>(std::strtoul(s.substr(i, 4).c_str(), nullptr, 16));
                        i += 4;
                        if (cp < 0x80) out += static_cast<char>(cp);
                        else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
                        else { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
                        break;
                    }
                    default: out += e;         // \" \\ \/
                }
            } else out += c;
        }
        if (i >= s.size()) return false;
        ++i;                                   // comilla de cierre
        return true;
    }

    bool arreglo(Json& v) {
        v.tipo_ = Json::Tipo::ARREGLO;
        ++i; saltar();
        if (i < s.size() && s[i] == ']') { ++i; return true; }
        while (true) {
            saltar();
            Json e;
            if (!valor(e)) return false;
            v.valores_.push_back(std::move(e));
            saltar();
            if (i < s.size() && s[i] == ',') { ++i; continue; }
            if (i < s.size() && s[i] == ']') { ++i; return true; }
            return false;
        }
    }

    bool objeto(Json& v) {
        v.tipo_ = Json::Tipo::OBJETO;
        ++i; saltar();
        if (i < s.size() && s[i] == '}') { ++i; return true; }
        while (true) {
            saltar();
            if (i >= s.size() || s[i] != '"') return false;
            std::string clave;
            if (!cadena(clave)) return false;
            saltar();
            if (i >= s.size() || s[i] != ':') return false;
            ++i; saltar();
            Json e;
            if (!valor(e)) return false;
            v.claves_.push_back(std::move(clave));
            v.valores_.push_back(std::move(e));
            saltar();
            if (i < s.size() && s[i] == ',') { ++i; continue; }
            if (i < s.size() && s[i] == '}') { ++i; return true; }
            return false;
        }
    }
};

Json Json::leer(const std::string& texto, const std::string& origen) {
    Json j;
    AnalizadorJson a(texto);
    std::string detalle;
    if (!a.analizar(j, &detalle)) throw ErrorFormato(origen, detalle);
    return j;
}

Json Json::leerArchivo(const std::string& ruta) {
    std::ifstream f(rutaArchivo(ruta), std::ios::binary);     // UTF-8 → ruta nativa (tildes en Windows)
    if (!f) throw ErrorArchivo("el archivo (o no se puede abrir)", ruta);
    std::stringstream ss;
    ss << f.rdbuf();
    return leer(ss.str(), ruta);
}

Json Json::parsear(const std::string& texto, std::string* error) {
    try {
        return leer(texto);
    } catch (const ErrorJuego& e) {
        if (error) *error = e.what();
        return Json();
    }
}

Json Json::desdeArchivo(const std::string& ruta, std::string* error) {
    try {
        return leerArchivo(ruta);
    } catch (const ErrorJuego& e) {
        if (error) *error = e.what();
        return Json();
    }
}

const Json& Json::operator[](const std::string& clave) const {
    static const Json nulo;
    for (std::size_t k = 0; k < claves_.size(); ++k)
        if (claves_[k] == clave) return valores_[k];
    return nulo;
}

const Json& Json::operator[](std::size_t i) const {
    static const Json nulo;
    return (tipo_ == Tipo::ARREGLO && i < valores_.size()) ? valores_[i] : nulo;
}

bool Json::tiene(const std::string& clave) const {
    for (const auto& k : claves_)
        if (k == clave) return true;
    return false;
}
