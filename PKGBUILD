# Maintainer: QSpanishTV <qspanishtv@localhost>
#
# PKGBUILD para Arch Linux y derivadas (CachyOS, Manjaro, EndeavourOS...).
#
# Compila enlazando DINÁMICAMENTE contra la Qt 6 compartida que instala pacman
# (qt6-base, qt6-multimedia, qt6-svg). No se descarga ni se embebe una Qt
# estática: los plugins de canal son módulos .so cargados en tiempo de
# ejecución y deben compartir el mismo runtime Qt que la aplicación.
#
# Uso recomendado desde la raíz del proyecto:
#     ./make-arch-package.sh
#
# Ese script crea el tarball de fuentes, lo copia junto a este PKGBUILD en un
# directorio temporal y ejecuta `makepkg -si`. Si prefieres hacerlo a mano:
#     tar --transform 's,^\./,qspanishtv-0.1.0/,' \
#         --exclude='cmake-build-*' --exclude='.idea' --exclude='.git' \
#         -czf qspanishtv-0.1.0.tar.gz .
#     makepkg -si
#
# El paquete instala:
#   /usr/bin/qspanishtv
#   /usr/lib/qspanishtv/plugins/*.so
#   /usr/share/applications/qspanishtv.desktop
#   /usr/share/icons/hicolor/scalable/apps/qspanishtv.svg
#   /usr/share/licenses/qspanishtv/LICENSE
#   /usr/share/qspanishtv/kwin/qspanishtv-pip.js

pkgname=qspanishtv
pkgver=0.1.0
pkgrel=1
pkgdesc='Televisión española en directo con plugins y PiP nativo para KDE'
arch=('x86_64' 'aarch64')
url='https://qspanishtv.local'
license=('MIT')
depends=(
    'hicolor-icon-theme'
    'qt6-base'
    'qt6-multimedia'
    'qt6-svg'
)
makedepends=(
    'cmake'
    'ninja'
)
# No se empaqueta ninguna biblioteca Qt: se usan las del sistema.
options=('!debug')

source=("$pkgname-$pkgver.tar.gz")
sha256sums=('SKIP')

build() {
    cd "$pkgname-$pkgver"

    cmake -S . -B build \
        -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr \
        -DCMAKE_INSTALL_LIBDIR=lib \
        -DBUILD_SHARED_LIBS=ON \
        -DCMAKE_SKIP_INSTALL_RPATH=ON

    cmake --build build
}

package() {
    cd "$pkgname-$pkgver"

    DESTDIR="$pkgdir" cmake --install build

    # CMake ya instala el lanzador y el icono; se comprueban aquí para que un
    # fallo de empaquetado no genere un paquete sin entrada de menú.
    test -x "$pkgdir/usr/bin/qspanishtv"
    test -f "$pkgdir/usr/share/applications/qspanishtv.desktop"
    test -f "$pkgdir/usr/share/icons/hicolor/scalable/apps/qspanishtv.svg"
    test -f "$pkgdir/usr/share/licenses/qspanishtv/LICENSE"
}
