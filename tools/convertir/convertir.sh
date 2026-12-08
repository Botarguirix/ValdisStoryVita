#!/usr/bin/env bash
# Convertidor: genera en TU PC, desde TU copia de Steam, el VPK rápido (AOT) y la carpeta para la PS Vita.
# No descarga el juego ni lo reparte. Lo que genera deriva del juego: solo para uso personal.
# Uso (MSYS2 UCRT64): bash tools/convertir/convertir.sh ["carpeta del juego"]      o doble clic en CONVERTIR.bat
set -u -o pipefail
RAIZ="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$RAIZ"
SHA=0a9c913393a30039f696df796d94f0b290c2871febb44a58ad9178f5647d010f   # Steam build 722041
SALIDA="$RAIZ/work/para_la_vita"; REG="$RAIZ/work/convertir.log"; mkdir -p "$RAIZ/work"; : > "$REG"
paso() { printf '\n== %s\n' "$1" | tee -a "$REG"; }
falla() { printf '\nNO SE PUDO CONTINUAR: %s\n' "$1" | tee -a "$REG"; printf 'Registro completo: %s\n' "$REG"; exit 1; }
pregunta() { [ -t 0 ] || return 1; local r; read -r -p "$1 " r; printf '%s' "$r"; }

paso "1/5 Herramientas del PC"
export PATH="/ucrt64/bin:$PATH"
FALTAN=()
for par in g++:gcc cmake:cmake ninja:ninja; do
    [ -x "/ucrt64/bin/${par%%:*}.exe" ] || FALTAN+=("mingw-w64-ucrt-x86_64-${par##*:}")
done
[ -f /ucrt64/include/zlib.h ] || FALTAN+=(mingw-w64-ucrt-x86_64-zlib)
if [ ${#FALTAN[@]} -gt 0 ]; then
    echo "Faltan paquetes de MSYS2: ${FALTAN[*]}"
    case "$(pregunta '¿Los instalo ahora con pacman (descarga de internet)? [s/N]')" in
        s|S) pacman -S --needed --noconfirm "${FALTAN[@]}" || falla "pacman no pudo instalar los paquetes" ;;
        *) falla "instálalos con:  pacman -S --needed ${FALTAN[*]}" ;;
    esac
fi
echo "correcto"

paso "2/5 VitaSDK"
[ -n "${VITASDK:-}" ] || VITASDK=/c/vitasdk
VITASDK="$(cygpath -u "$VITASDK")"
[ -x "$VITASDK/bin/arm-vita-eabi-g++.exe" ] || falla "no está VitaSDK en $VITASDK. Instálalo desde https://vitasdk.org (o define VITASDK)"
LIBS=()
for l in vitaGL vitashark SceShaccCgExt mathneon taihen_stub vorbisfile vorbis ogg z; do [ -f "$VITASDK/arm-vita-eabi/lib/lib$l.a" ] || LIBS+=("$l"); done
[ ${#LIBS[@]} -eq 0 ] || falla "a VitaSDK le faltan librerías: ${LIBS[*]}. Instálalas con vdpm (./install-all.sh)"
export PATH="$VITASDK/bin:$PATH" VITASDK="$(cygpath -m "$VITASDK")"
echo "correcto: $VITASDK"

paso "3/5 Tu copia del juego (Steam)"
JUEGO=""
busca() {   # acepta la carpeta del juego o la ruta a data.win
    local d; d="$(cygpath -u "${1//\"/}" 2>/dev/null)" || return 1
    d="${d%/data.win}"
    [ -f "$d/data.win" ] && { JUEGO="$d"; return 0; }
    return 1
}
if [ $# -ge 1 ]; then busca "$1" || falla "en '$1' no está data.win"
else
    STEAMS=("/c/Program Files (x86)/Steam" "/c/Program Files/Steam" /c/SteamLibrary /d/Steam /d/SteamLibrary /e/Steam /e/SteamLibrary /f/SteamLibrary)
    for s in "${STEAMS[@]}"; do busca "$s/steamapps/common/ValdisStoryAbyssalCity" && break; done
    if [ -z "$JUEGO" ]; then
        echo "No la encuentro. En Steam: clic derecho en el juego, Administrar, Ver archivos locales."
        r="$(pregunta 'Arrastra aquí esa carpeta y pulsa Intro:')"; [ -n "$r" ] && busca "$r" || falla "sin tu copia del juego no se puede generar nada"
    fi
fi
echo "encontrada: $JUEGO"
[ "$(sha256sum "$JUEGO/data.win" | cut -c1-64)" = "$SHA" ] || falla "data.win no es el de la versión admitida (Steam build 722041, ver README)"
for f in data_1 data_2 data_5; do [ -d "$JUEGO/$f" ] || falla "a tu copia le falta la carpeta $f (verifica los archivos en Steam)"; done
ls "$JUEGO"/music_*.ogg >/dev/null 2>&1 || falla "a tu copia le faltan los archivos music_*.ogg (verifica los archivos en Steam)"
echo "versión correcta"

paso "4/5 Traducir y compilar tu VPK (la primera vez, de 30 minutos a varias horas)"
# un proceso por cada 2 GB de RAM, sin pasar de los hilos del PC
RAM=$(awk '/MemTotal/ {print int($2/1048576)}' /proc/meminfo); J=$(( (RAM + 1) / 2 )); N=$(nproc)
[ "$J" -gt "$N" ] && J=$N; [ "$J" -lt 1 ] && J=1
echo "$J procesos a la vez (RAM: ${RAM} GB)"
bash tools/build_aot_vpk.sh "$JUEGO" -j "$J" 2>&1 | tee -a "$REG" | grep --line-buffered -E '^== |^\[[0-9]+/[0-9]+\]|AVISO' | cut -c1-70
[ "${PIPESTATUS[0]}" = 0 ] && [ -f build/vsvita_aot_personal.vpk ] || { grep -m5 -iE 'error' "$REG"; falla "la compilación falló"; }
echo "correcto"

paso "5/5 Preparar la carpeta para la Vita"
D="$SALIDA/data/valdis/game"; mkdir -p "$D"
cp "$JUEGO/data.win" "$D/" && cp -r "$JUEGO/data_1" "$JUEGO/data_2" "$JUEGO/data_5" "$D/" && cp "$JUEGO"/music_*.ogg "$D/" || falla "no se pudieron copiar los archivos del juego (¿hay unos 400 MB libres?)"
cp build/vsvita_aot_personal.vpk "$SALIDA/valdis_personal.vpk" || falla "no se pudo copiar el VPK"
printf '%s\r\n' "Para tu PS Vita (con VitaShell, por USB o FTP):" "1. Copia la carpeta data a la raíz de ux0: (combinar carpetas). Si ya jugabas con el port, puedes saltar este paso." "2. Copia valdis_personal.vpk a la Vita e instálalo. Tus partidas se conservan." "3. Abre el juego. La primera vez convierte los datos (unos minutos, con barra de progreso)." "" "Hace falta ur0:data/libshacccg.suprx." "Solo para uso personal: no compartas el VPK ni los datos." > "$SALIDA/LEEME.txt"

paso "LISTO"
echo "Todo está en: $(cygpath -w "$SALIDA")"
