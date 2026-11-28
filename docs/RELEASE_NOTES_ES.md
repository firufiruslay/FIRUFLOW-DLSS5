## Cómo instalar FIRUFLOW DLSS5

1. Descarga **`FIRUFLOW-DLSS5-…-NVIDIA-win64-setup.exe`** de la lista de archivos de abajo.
2. Ábrelo. Si Windows muestra "Windows protegió tu PC", pulsa **Más información → Ejecutar de
   todas formas**. El instalador no lleva firma de pago y por eso Windows avisa.
3. Sigue el asistente. No pide permisos de administrador: se instala solo para tu usuario.
4. Al abrir la app por primera vez, introduce tu **clave** (`FIRU-XXXX-XXXX-XXXX-XXXX`) y acepta
   los términos.
5. El **asistente de primer arranque** te dice qué motores puede usar tu tarjeta gráfica y qué
   falta.

## Requisitos

- Windows 10 u 11 de 64 bits.
- Una tarjeta gráfica con DirectX 12. Las funciones DLSS, RTX Video y generación de fotogramas de
  NVIDIA necesitan una **NVIDIA RTX** y un driver reciente.

## Otros archivos

- `…-portable.zip`: la misma app sin instalador. Descomprímela y abre `Veyra.exe`. Antes de borrar
  la carpeta, libera el equipo en **Ajustes → Licencia**, porque el ZIP no tiene desinstalador
  que lo haga por ti.
- `SHA256SUMS.txt`: las sumas de comprobación de los archivos.

## Si algo no funciona

En **Ajustes → Acerca de → Exportar diagnóstico** se guarda un ZIP con los registros, la tarjeta
gráfica, el driver y el motor activo. Mándalo junto con lo que pasó.

FIRUFLOW DLSS5 es software libre (GPL-3.0), basado en Veyra NR. El código fuente está en este
mismo repositorio.
