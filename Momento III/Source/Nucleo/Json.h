#pragma once
// Lector JSON mínimo (sin dependencias): lo justo para cargar nivel1_colisiones.json y las hojas de sprites.
#include <string>
#include <vector>

class Json {
public:
    enum class Tipo { NULO, BOOL, NUMERO, TEXTO, ARREGLO, OBJETO };

    Json() = default;
    // Lanzan excepciones: ErrorArchivo si no se puede abrir, ErrorFormato si el texto no es JSON válido.
    static Json leerArchivo(const std::string& ruta);
    static Json leer(const std::string& texto, const std::string& origen = "texto JSON");
    // Versiones que no lanzan: si algo falla devuelven NULO y llenan 'error' (atrapan la excepción por dentro).
    static Json parsear(const std::string& texto, std::string* error = nullptr);
    static Json desdeArchivo(const std::string& ruta, std::string* error = nullptr);

    Tipo tipo() const { return tipo_; }
    bool esNulo() const { return tipo_ == Tipo::NULO; }
    bool esObjeto() const { return tipo_ == Tipo::OBJETO; }
    bool esArreglo() const { return tipo_ == Tipo::ARREGLO; }

    // Acceso seguro: si no existe devuelve un valor NULO (nunca falla).
    const Json& operator[](const std::string& clave) const;
    const Json& operator[](std::size_t i) const;
    bool tiene(const std::string& clave) const;
    std::size_t tam() const { return valores_.size(); }
    const std::vector<std::string>& claves() const { return claves_; }

    double num(double def = 0.0) const { return tipo_ == Tipo::NUMERO ? numero_ : def; }
    int entero(int def = 0) const { return tipo_ == Tipo::NUMERO ? static_cast<int>(numero_ + (numero_ < 0 ? -0.5 : 0.5)) : def; }
    bool booleano(bool def = false) const { return tipo_ == Tipo::BOOL ? bool_ : def; }
    std::string texto(const std::string& def = "") const { return tipo_ == Tipo::TEXTO ? texto_ : def; }

private:
    friend class AnalizadorJson;
    Tipo tipo_ = Tipo::NULO;
    double numero_ = 0.0;
    bool bool_ = false;
    std::string texto_;
    std::vector<std::string> claves_;     // solo en objetos (mismo orden que valores_)
    std::vector<Json> valores_;           // elementos del arreglo o valores del objeto
};
