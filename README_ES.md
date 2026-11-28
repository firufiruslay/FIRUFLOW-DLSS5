<div align="center">

<img src="assets/firuslay-wordmark.gif" alt="FIRUSLAY" width="600">

# FIRUFLOW DLSS5

### Mejora de vídeo en tiempo real con la GPU, para Windows

**Superresolución · Reducción de ruido · HDR · Generación de fotogramas · Captura · Streaming de PS5 / Xbox / PC**

La herramienta detrás de [@firuflow](https://www.tiktok.com/@firuflow).

[**⬇️ Descargar**](https://licenses-production-e1163291.up.railway.app/descargar)
&nbsp;·&nbsp;
[**🐛 Informar de un problema**](https://github.com/firufiruslay/FIRUFLOW-DLSS5/issues)
&nbsp;·&nbsp;
[**🇬🇧 English**](README.md)
&nbsp;·&nbsp;
[**🇨🇳 简体中文**](README_CN.md)

</div>

---

## Qué es

FIRUFLOW DLSS5 coge la imagen que llega al PC (un vídeo, una capturadora, una consola o un
stream de juego) y la mejora con la tarjeta gráfica mientras se reproduce. El escalado, la
reducción de ruido, el HDR y la generación de fotogramas van en una sola cadena, así que los
mismos ajustes valen para ver, grabar y exportar.

## Descargar e instalar

1. Entra en la **[página de descarga](https://licenses-production-e1163291.up.railway.app/descargar)**
   y baja el instalador. También están en la pestaña
   [Releases](https://github.com/firufiruslay/FIRUFLOW-DLSS5/releases/latest) de este repositorio.
2. Ábrelo. Si Windows dice "Windows protegió tu PC", pulsa **Más información → Ejecutar de todas
   formas**. El aviso sale porque el instalador no lleva una firma de pago.
3. No hace falta ser administrador: se instala para tu usuario.

**Requisitos:**
- Windows 10 u 11 de 64 bits.
- Una tarjeta gráfica con DirectX 12.
- Para DLSS, RTX Video y la generación de fotogramas de NVIDIA, una **NVIDIA RTX** con el driver
  al día.

## El primer arranque

- **La clave.** La app pide una clave (`FIRU-XXXX-XXXX-XXXX-XXXX`) y que aceptes los términos.
  - Activar necesita internet la primera vez.
  - Luego funciona sin conexión: el token dura 30 días y, si caduca, hay 14 días más de gracia.
  - Cada clave sirve para un número limitado de equipos.
- **El asistente.** Te enseña:
  - tu tarjeta gráfica y la versión del driver;
  - qué motores puedes usar y cuáles no, con el motivo;
  - qué componentes de NVIDIA no van en la descarga y en qué carpeta ponerlos si los tienes. Esa
    carpeta también se abre desde **Ajustes → Componentes y licencias**.
- **Estilo FIRUFLOW.** Es el aspecto de los TikToks en un clic: sombras frías, negros profundos,
  altas luces suaves y más textura. Está en el asistente y en el panel **Color**.

## Cambiar de equipo

Desde **Ajustes → Licencia → Liberar este equipo** la plaza vuelve a la clave y puedes activarla
en otro equipo. Al desinstalar se libera sola. La versión portable (ZIP) no tiene desinstalador:
libérala desde Ajustes antes de borrar la carpeta.

## Si algo no funciona

**Ajustes → Acerca de → Exportar diagnóstico** guarda un ZIP con:
- los registros;
- la tarjeta gráfica y el driver;
- el estado de cada motor.

Adjúntalo al [informe del problema](https://github.com/firufiruslay/FIRUFLOW-DLSS5/issues) junto
con lo que pasó. La clave no va dentro del ZIP.

## Compilar desde el código

Solo en Windows. Necesitas MSVC 2022, Qt 6.8.3 (`msvc2022_64`), el SDK de Windows con D3D12 y el
SDK NGX de NVIDIA. La compilación de referencia es el workflow
[`.github/workflows/windows-build.yml`](.github/workflows/windows-build.yml).

Para compilar sin la activación, configura con `-DVEYRA_LICENSE_PUBLIC_KEY=`. La comprobación es
de cortesía: los términos permiten quitarla, y la licencia GPL-3.0 te da derecho a hacerlo.

## Licencia y créditos

- El código original es GPL-3.0.
- La aplicación de streaming combinada con Chiaki también está sujeta a la AGPL-3.0, con su
  excepción de OpenSSL (`licenses/remoteplay`).
- Las fuentes de terceros, sus commits fijados y las modificaciones archivo por archivo están en
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Proyecto original: [Likely7/Veyra-NRVideo](https://github.com/Likely7/Veyra-NRVideo), de
[@likely2002](https://x.com/likely2002). El motor viene de ahí, y la licencia exige mantener este
crédito.
