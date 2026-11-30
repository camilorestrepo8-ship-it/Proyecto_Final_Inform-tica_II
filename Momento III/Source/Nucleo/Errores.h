#pragma once
// =============================================================================================
// EXCEPCIONES DEL JUEGO
//
// Se usan solo donde algo puede salir mal por causas externas al código: un archivo que falta o no se puede abrir
// (las imágenes, los mapas JSON), un archivo que sí está pero tiene un contenido que no sirve (JSON roto o sin un
// dato obligatorio) y un valor físico imposible que llegue desde esos archivos (una masa de 0, un resorte sin
// rigidez, un péndulo sin cuerda). Quien lanza no decide qué hacer; quien carga (Recursos, Mapa, cada Nivel)
// atrapa el ErrorJuego y lo convierte en el mensaje que ve el jugador. Como todo lo creado con memoria dinámica
// vive en std::unique_ptr, si una excepción corta la carga a la mitad no queda memoria perdida.
//
//   std::runtime_error
//     └── ErrorJuego            (base: cualquier error del juego)
//           ├── ErrorArchivo    (falta un archivo o no se puede abrir)
//           ├── ErrorFormato    (el archivo existe pero su contenido no sirve)
//           └── ErrorParametro  (un modelo físico recibió un valor imposible)
// =============================================================================================
#include <stdexcept>
#include <string>

class ErrorJuego : public std::runtime_error {
public:
    explicit ErrorJuego(const std::string& mensaje) : std::runtime_error(mensaje) {}
};

class ErrorArchivo : public ErrorJuego {
public:
    // queEs: «la imagen», «el mapa del nivel 1»… → «Falta la imagen: assets/…»
    ErrorArchivo(const std::string& queEs, const std::string& ruta) : ErrorJuego("Falta " + queEs + ": " + ruta), ruta_(ruta) {}
    const std::string& ruta() const { return ruta_; }

private:
    std::string ruta_;
};

class ErrorFormato : public ErrorJuego {
public:
    ErrorFormato(const std::string& ruta, const std::string& detalle)
        : ErrorJuego("El archivo " + ruta + " no tiene el formato esperado: " + detalle), ruta_(ruta) {}
    const std::string& ruta() const { return ruta_; }

private:
    std::string ruta_;
};

class ErrorParametro : public ErrorJuego {
public:
    explicit ErrorParametro(const std::string& mensaje) : ErrorJuego(mensaje) {}
};
