#pragma once

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <utility>

/**
 * Utilidades para listas de reproducción HLS.
 *
 * Los canales en directo publican una lista maestra con varios perfiles de
 * vídeo, pistas de audio alternativas y subtítulos. FFmpeg analiza todas las
 * variantes antes de empezar a reproducir, así que el arranque puede tardar
 * varios segundos. Si la lista maestra se puede reducir a una sola variante
 * (y, si hace falta, una sola pista de audio), el reproductor arranca antes.
 *
 * La variante elegida no debe ser siempre la de más calidad: un perfil 1080p
 * puede tener segmentos de varios megabytes que en una conexión lenta tardan
 * mucho en descargarse. Por eso también se puede escoger según el ancho de
 * banda medido.
 */
namespace QSpanishTV::Hls {

struct Variant
{
    QUrl url;
    int bandwidth = 0;
    int width = 0;
    int height = 0;
    QString audioGroup;
};

struct AudioRendition
{
    QString group;
    QString name;
    QUrl url;
    bool isDefault = false;
    bool isAutoselect = false;
};

struct Playlist
{
    QList<Variant> variants;
    // Pista de audio externa por grupo, solo cuando el audio no va dentro de
    // los segmentos de vídeo.
    QMap<QString, AudioRendition> externalAudio;
    QSet<QString> groupsWithDefault;
    bool isMaster = false;
};

struct Selection
{
    QUrl variantUrl;
    QUrl audioUrl;
    QString audioGroup;
    QString audioName;
    int bandwidth = 0;
    int width = 0;
    int height = 0;

    bool hasExternalAudio() const { return !audioUrl.isEmpty(); }
    bool isValid() const { return !variantUrl.isEmpty(); }
};

/**
 * Devuelve el valor de un atributo HLS, por ejemplo `BANDWIDTH=5000000` o
 * `CODECS="avc1.4d401f,mp4a.40.2"`.
 */
inline QString attribute(const QString &line, const QString &name)
{
    int from = 0;
    while (from < line.size()) {
        const int position = line.indexOf(name, from, Qt::CaseSensitive);
        if (position < 0)
            return {};

        const bool atBoundary = position == 0 || line.at(position - 1) == QLatin1Char(',')
            || line.at(position - 1) == QLatin1Char(':');
        int cursor = position + name.size();
        if (!atBoundary || cursor >= line.size() || line.at(cursor) != QLatin1Char('=')) {
            from = cursor;
            continue;
        }

        ++cursor;
        if (cursor >= line.size())
            return {};

        if (line.at(cursor) == QLatin1Char('"')) {
            const int end = line.indexOf(QLatin1Char('"'), cursor + 1);
            return end < 0 ? QString() : line.mid(cursor + 1, end - cursor - 1);
        }

        int end = line.indexOf(QLatin1Char(','), cursor);
        if (end < 0)
            end = line.size();
        return line.mid(cursor, end - cursor).trimmed();
    }
    return {};
}

/**
 * Analiza una lista maestra: variantes de vídeo y pistas de audio.
 */
inline Playlist parsePlaylist(const QByteArray &playlistData, const QUrl &playlistUrl)
{
    Playlist playlist;

    const QString text = QString::fromUtf8(playlistData);
    if (!text.contains(QStringLiteral("#EXT-X-STREAM-INF")))
        return playlist;
    playlist.isMaster = true;

    QStringList lines = text.split(QLatin1Char('\n'));
    for (QString &line : lines)
        line = line.trimmed();

    QList<AudioRendition> audioRenditions;
    for (const QString &line : std::as_const(lines)) {
        if (!line.startsWith(QStringLiteral("#EXT-X-MEDIA:")))
            continue;
        if (attribute(line, QStringLiteral("TYPE")) != QStringLiteral("AUDIO"))
            continue;
        if (attribute(line, QStringLiteral("GROUP-ID")).isEmpty())
            continue;

        const QString uri = attribute(line, QStringLiteral("URI"));
        audioRenditions.append(AudioRendition{
            attribute(line, QStringLiteral("GROUP-ID")),
            attribute(line, QStringLiteral("NAME")),
            uri.isEmpty() ? QUrl() : playlistUrl.resolved(QUrl(uri)),
            attribute(line, QStringLiteral("DEFAULT")) == QStringLiteral("YES"),
            attribute(line, QStringLiteral("AUTOSELECT")) == QStringLiteral("YES"),
        });
    }

    // La pista de audio por defecto de cada grupo decide si el audio está
    // multiplexado en la variante. Solo hay audio externo cuando el perfil
    // por defecto (o, en su defecto, el autoseleccionado) apunta a otra lista.
    for (const AudioRendition &rendition : std::as_const(audioRenditions)) {
        if (!rendition.isDefault)
            continue;
        playlist.groupsWithDefault.insert(rendition.group);
        if (!rendition.url.isEmpty())
            playlist.externalAudio.insert(rendition.group, rendition);
    }
    for (const AudioRendition &rendition : std::as_const(audioRenditions)) {
        if (rendition.url.isEmpty() || playlist.externalAudio.contains(rendition.group)
            || playlist.groupsWithDefault.contains(rendition.group)) {
            continue;
        }
        if (rendition.isAutoselect)
            playlist.externalAudio.insert(rendition.group, rendition);
    }

    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines.at(i);
        if (!line.startsWith(QStringLiteral("#EXT-X-STREAM-INF:")))
            continue;

        Variant variant;
        variant.bandwidth = attribute(line, QStringLiteral("BANDWIDTH")).toInt();
        variant.audioGroup = attribute(line, QStringLiteral("AUDIO"));

        const QString resolution = attribute(line, QStringLiteral("RESOLUTION"));
        const int separator = resolution.indexOf(QLatin1Char('x'));
        if (separator > 0) {
            variant.width = resolution.left(separator).toInt();
            variant.height = resolution.mid(separator + 1).toInt();
        }

        // La URI de la variante es la siguiente línea que no sea un comentario.
        for (int j = i + 1; j < lines.size(); ++j) {
            if (lines.at(j).isEmpty() || lines.at(j).startsWith(QLatin1Char('#')))
                continue;
            variant.url = playlistUrl.resolved(QUrl(lines.at(j)));
            i = j;
            break;
        }

        if (!variant.url.isEmpty() && variant.url.isValid())
            playlist.variants.append(variant);
    }

    return playlist;
}

/**
 * Variantes que se pueden usar solas sin perder el audio.
 *
 * `variantsAreMuxed` permite indicar que, aunque la lista maestra declare una
 * pista de audio aparte, las variantes ya incluyen el audio (algunos
 * proveedores, como Atresplayer, publican ambas cosas a la vez).
 */
inline QList<Variant> playableVariants(const Playlist &playlist, bool variantsAreMuxed)
{
    QList<Variant> variants;
    variants.reserve(playlist.variants.size());
    for (const Variant &variant : playlist.variants) {
        if (!variantsAreMuxed && !variant.audioGroup.isEmpty()
            && !playlist.externalAudio.contains(variant.audioGroup)
            && !playlist.groupsWithDefault.contains(variant.audioGroup)) {
            // Grupo de audio desconocido: se conserva la lista maestra.
            continue;
        }
        variants.append(variant);
    }
    return variants;
}

inline Selection selectionFor(const Playlist &playlist, const Variant &variant,
                              bool variantsAreMuxed)
{
    Selection selection;
    selection.variantUrl = variant.url;
    selection.bandwidth = variant.bandwidth;
    selection.width = variant.width;
    selection.height = variant.height;
    selection.audioGroup = variant.audioGroup;

    if (!variantsAreMuxed && !variant.audioGroup.isEmpty()) {
        const auto audio = playlist.externalAudio.constFind(variant.audioGroup);
        if (audio != playlist.externalAudio.constEnd()) {
            selection.audioUrl = audio->url;
            selection.audioName = audio->name;
        }
    }

    return selection;
}

/**
 * Escoge la mejor variante de hasta `maxHeight` píxeles.
 */
inline Selection selectVariant(const QByteArray &playlistData, const QUrl &playlistUrl,
                               int maxHeight = 1080, bool variantsAreMuxed = false)
{
    const Playlist playlist = parsePlaylist(playlistData, playlistUrl);
    const QList<Variant> variants = playableVariants(playlist, variantsAreMuxed);
    if (variants.isEmpty())
        return {};

    const Variant *best = &variants.first();
    for (const Variant &variant : std::as_const(variants)) {
        const bool fits = variant.height <= maxHeight;
        const bool bestFits = best->height <= maxHeight;
        if (fits != bestFits) {
            if (fits)
                best = &variant;
            continue;
        }
        if (variant.height != best->height) {
            if (variant.height > best->height)
                best = &variant;
            continue;
        }
        if (variant.bandwidth > best->bandwidth)
            best = &variant;
    }

    return selectionFor(playlist, *best, variantsAreMuxed);
}

/**
 * Escoge la variante de menor bitrate. Sirve para medir el ancho de banda con
 * un segmento pequeño sin gastar muchos datos.
 */
inline Selection lowestBandwidthVariant(const QByteArray &playlistData,
                                        const QUrl &playlistUrl,
                                        bool variantsAreMuxed = false)
{
    const Playlist playlist = parsePlaylist(playlistData, playlistUrl);
    const QList<Variant> variants = playableVariants(playlist, variantsAreMuxed);
    if (variants.isEmpty())
        return {};

    const Variant *best = &variants.first();
    for (const Variant &variant : std::as_const(variants)) {
        if (variant.bandwidth < best->bandwidth
            || (variant.bandwidth == best->bandwidth && variant.height < best->height)) {
            best = &variant;
        }
    }

    return selectionFor(playlist, *best, variantsAreMuxed);
}

/**
 * Escoge la mejor variante que quepa en `bytesPerSecond` (dejando un margen
 * para que la reproducción no se corte). Si no cabe ninguna, usa la más baja.
 */
inline Selection selectForBandwidth(const QByteArray &playlistData,
                                    const QUrl &playlistUrl, qint64 bytesPerSecond,
                                    bool variantsAreMuxed = false, int maxHeight = 1080)
{
    const Playlist playlist = parsePlaylist(playlistData, playlistUrl);
    const QList<Variant> variants = playableVariants(playlist, variantsAreMuxed);
    if (variants.isEmpty())
        return {};

    const qint64 bitrateLimit = qMax<qint64>(1, bytesPerSecond) * 8 * 3 / 4;

    const Variant *best = nullptr;
    const Variant *lowest = &variants.first();
    for (const Variant &variant : std::as_const(variants)) {
        if (variant.bandwidth < lowest->bandwidth
            || (variant.bandwidth == lowest->bandwidth && variant.height < lowest->height)) {
            lowest = &variant;
        }
        if (variant.height > maxHeight)
            continue;
        if (variant.bandwidth <= bitrateLimit
            && (!best || variant.bandwidth > best->bandwidth
                || (variant.bandwidth == best->bandwidth
                    && variant.height > best->height))) {
            best = &variant;
        }
    }

    return selectionFor(playlist, best ? *best : *lowest, variantsAreMuxed);
}

/**
 * Devuelve la URL del primer segmento de una lista de segmentos (no maestra).
 */
inline QUrl firstSegment(const QByteArray &playlistData, const QUrl &playlistUrl)
{
    const QString playlist = QString::fromUtf8(playlistData);
    if (!playlist.contains(QStringLiteral("#EXTINF")))
        return {};

    const QStringList lines = playlist.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        const QUrl url = playlistUrl.resolved(QUrl(line));
        return url.isValid() ? url : QUrl();
    }
    return {};
}

/**
 * Posición (en milisegundos) del segmento por el que empieza un directo.
 *
 * En un directo HLS FFmpeg arranca unos segmentos antes del final de la lista
 * (`live_start_index`, 3 por defecto) y Qt pone su reloj a cero. Si la lista
 * ya llevaba un rato publicándose, el primer fotograma está en una posición
 * posterior y el reproductor espera sin mostrar nada hasta que el reloj llega
 * a ese instante (pueden ser decenas de segundos).
 *
 * Devuelve la posición del principio del segmento `segmentsFromEnd` antes del
 * final. Buscar esa posición al cargar el flujo hace que FFmpeg empiece en ese
 * segmento y su primer fotograma coincida con el reloj: la imagen sale
 * enseguida.
 *
 * Devuelve -1 si la lista no es de un directo (tiene `#EXT-X-ENDLIST`) o no se
 * puede calcular.
 */
inline qint64 liveStartPositionMs(const QByteArray &playlistData, int segmentsFromEnd = 2)
{
    const QString playlist = QString::fromUtf8(playlistData);
    if (playlist.contains(QStringLiteral("#EXT-X-ENDLIST")))
        return -1;

    QList<double> durations;
    double pendingDuration = -1;
    const QStringList lines = playlist.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QStringLiteral("#EXTINF:"))) {
            bool ok = false;
            const double value =
                line.mid(8).section(QLatin1Char(','), 0, 0).toDouble(&ok);
            pendingDuration = ok && value > 0 ? value : -1;
        } else if (!line.isEmpty() && !line.startsWith(QLatin1Char('#'))) {
            if (pendingDuration > 0)
                durations.append(pendingDuration);
            pendingDuration = -1;
        }
    }

    if (durations.isEmpty())
        return -1;

    const int startIndex = qMax(0, durations.size() - qMax(segmentsFromEnd, 1));
    if (startIndex == 0)
        return 0;

    double milliseconds = 0;
    for (int i = 0; i < startIndex; ++i)
        milliseconds += durations.at(i) * 1000.0;
    return qint64(milliseconds);
}

/**
 * Construye una lista maestra mínima con la variante escogida y, si hace
 * falta, su pista de audio. Se usa para canales cuyas variantes son solo de
 * vídeo, de forma que FFmpeg no tenga que analizar todas las pistas.
 */
inline QByteArray reducedMasterPlaylist(const Selection &selection)
{
    if (!selection.isValid())
        return {};

    QByteArray playlist = "#EXTM3U\n#EXT-X-VERSION:3\n";

    if (selection.hasExternalAudio()) {
        playlist += "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"";
        playlist += selection.audioGroup.toUtf8();
        playlist += "\",NAME=\"";
        playlist += selection.audioName.toUtf8();
        playlist += "\",DEFAULT=YES,AUTOSELECT=YES,URI=\"";
        playlist += selection.audioUrl.toString().toUtf8();
        playlist += "\"\n";
    }

    playlist += "#EXT-X-STREAM-INF:BANDWIDTH=";
    playlist += QByteArray::number(qMax(selection.bandwidth, 1));
    if (selection.width > 0 && selection.height > 0) {
        playlist += ",RESOLUTION=";
        playlist += QByteArray::number(selection.width);
        playlist += "x";
        playlist += QByteArray::number(selection.height);
    }
    if (selection.hasExternalAudio()) {
        playlist += ",AUDIO=\"";
        playlist += selection.audioGroup.toUtf8();
        playlist += "\"";
    }
    playlist += "\n";
    playlist += selection.variantUrl.toString().toUtf8();
    playlist += "\n";
    return playlist;
}

} // namespace QSpanishTV::Hls
