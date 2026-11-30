#include "AudioQt.h"
#include <algorithm>

#ifdef ESPADA_CON_SONIDO
#include <QMediaPlayer>
#include <QSoundEffect>
#include <QString>
#include <QUrl>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QAudioOutput>
#endif

namespace {
constexpr double FUNDIDO_S = 0.45;          // fundido de la música al cambiar de pista
constexpr double RAPIDEZ_BUCLE = 4.0;       // los bucles llegan a su volumen en ≈ 0,25 s
constexpr double RAPIDEZ_MUSICA = 3.0;

QUrl urlDe(const std::string& rutaUtf8) { return QUrl::fromLocalFile(QString::fromUtf8(rutaUtf8.c_str())); }
double acercar(double actual, double meta, double paso) {
    return actual < meta ? std::min(meta, actual + paso) : std::max(meta, actual - paso);
}
}  // namespace

AudioQt::AudioQt(const Recursos& rec) : rec_(rec) {}

AudioQt::~AudioQt() {
    for (auto& voces : efectos_) for (QSoundEffect* e : voces) { e->stop(); delete e; }
    for (QSoundEffect* b : bucles_) if (b) { b->stop(); delete b; }
    if (musica_) { musica_->stop(); delete musica_; }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    delete salida_;
#endif
}

bool AudioQt::disponible() { return true; }

// Se carga la primera vez que hace falta (la ventana ya existe y Qt Multimedia ya está listo).
void AudioQt::cargar() {
    cargado_ = true;
    for (std::size_t i = 0; i < N_SONIDOS; ++i) {
        const Sonido s = static_cast<Sonido>(i);
        const std::string ruta = rec_.rutaSonido(sonidos::archivo(s));
        if (ruta.empty()) continue;                                   // falta el archivo: ese efecto no suena
        for (int v = 0; v < sonidos::voces(s); ++v) {
            auto* e = new QSoundEffect();
            e->setSource(urlDe(ruta));
            efectos_[i].push_back(e);
        }
    }
    for (std::size_t i = 0; i < N_BUCLES; ++i) {
        const std::string ruta = rec_.rutaSonido(sonidos::archivo(static_cast<Bucle>(i)));
        if (ruta.empty()) continue;
        auto* b = new QSoundEffect();
        b->setSource(urlDe(ruta));
        b->setLoopCount(QSoundEffect::Infinite);
        b->setVolume(0.0f);
        bucles_[i] = b;
    }
    musica_ = new QMediaPlayer();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    salida_ = new QAudioOutput();
    musica_->setAudioOutput(salida_);
#else
    // Qt 5 no tiene setLoops: al terminar la pista se vuelve a empezar (si es de las que se repiten).
    QObject::connect(musica_, &QMediaPlayer::mediaStatusChanged, musica_, [this](QMediaPlayer::MediaStatus st) {
        if (st == QMediaPlayer::EndOfMedia && sonidos::musicaEnBucle(sonando_)) {
            musica_->setPosition(0);
            musica_->play();
        }
    });
#endif
    volumenMusica(0.0);
}

void AudioQt::reproducir(const std::vector<EventoSonido>& efectos) {
    if (efectos.empty()) return;
    if (!cargado_) cargar();
    for (const EventoSonido& ev : efectos) {
        const std::size_t i = static_cast<std::size_t>(ev.id);
        if (i >= N_SONIDOS || efectos_[i].empty()) continue;
        auto& voces = efectos_[i];
        QSoundEffect* e = nullptr;
        for (QSoundEffect* v : voces) if (!v->isPlaying()) { e = v; break; }
        if (!e) { e = voces[turno_[i] % voces.size()]; ++turno_[i]; e->stop(); }     // todas suenan: corta la más vieja
        e->setVolume(static_cast<float>(std::clamp(ev.volumen * sonidos::volumenBase(ev.id), 0.0, 1.0)));
        e->play();
    }
}

void AudioQt::ponerMusica(Musica m) {
    sonando_ = m;
    musica_->stop();
    const char* rel = sonidos::archivo(m);
    const std::string ruta = rel ? rec_.rutaSonido(rel) : std::string();
    if (ruta.empty()) return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    musica_->setSource(urlDe(ruta));
    musica_->setLoops(sonidos::musicaEnBucle(m) ? QMediaPlayer::Infinite : 1);
#else
    musica_->setMedia(urlDe(ruta));
#endif
    musica_->play();
}

void AudioQt::volumenMusica(double v) {
    v = std::clamp(v, 0.0, 1.0);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    salida_->setVolume(static_cast<float>(v));
#else
    musica_->setVolume(static_cast<int>(v * 100.0 + 0.5));
#endif
}

void AudioQt::aplicar(const EstadoAudio& estado, double dt) {
    if (!cargado_) cargar();
    dt = std::clamp(dt, 0.0, 0.1);

    // ---- bucles: suben y bajan suavemente; si quedan en silencio se detienen ----
    for (std::size_t i = 0; i < N_BUCLES; ++i) {
        QSoundEffect* b = bucles_[i];
        if (!b) continue;
        const double meta = estado.silencio ? 0.0 : std::clamp(estado.bucles[i], 0.0, 1.0);
        volBucle_[i] = estado.silencio ? 0.0 : acercar(volBucle_[i], meta, RAPIDEZ_BUCLE * dt);
        if (volBucle_[i] > 0.001) {
            b->setVolume(static_cast<float>(volBucle_[i] * sonidos::volumenBase(static_cast<Bucle>(i))));
            if (!b->isPlaying()) b->play();
        } else if (b->isPlaying()) {
            b->stop();
        }
    }

    // ---- música: si cambia la pista, baja la actual, cambia y sube la nueva ----
    if (estado.musica != sonando_) {
        const bool rapido = estado.musica == Musica::VICTORIA || estado.musica == Musica::DERROTA;
        fundido_ -= dt / (rapido ? 0.15 : FUNDIDO_S);
        if (fundido_ <= 0.0 || sonando_ == Musica::NINGUNA) {
            fundido_ = 0.0;
            ponerMusica(estado.musica);
        }
    } else {
        fundido_ = std::min(1.0, fundido_ + dt / FUNDIDO_S);
    }
    volMusica_ = acercar(volMusica_, estado.volumenMusica, RAPIDEZ_MUSICA * dt);
    volumenMusica(estado.silencio ? 0.0 : fundido_ * volMusica_ * sonidos::volumenBase(sonando_));
}

#else  // ---------------------------------------------- sin Qt Multimedia: el juego suena en silencio

AudioQt::AudioQt(const Recursos& rec) : rec_(rec) {}
AudioQt::~AudioQt() = default;
bool AudioQt::disponible() { return false; }
void AudioQt::reproducir(const std::vector<EventoSonido>&) {}
void AudioQt::aplicar(const EstadoAudio&, double) {}

#endif
