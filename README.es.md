> [!NOTE]
> **Declaración sobre el uso de IA:** este proyecto de recompilación se ha desarrollado íntegramente mediante IA.

<p align="center">
  <img src="assets/logo.png" alt="Dynasty Warriors: Gundam 2" width="700">
</p>
<p align="center"><a href="README.md">English</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.it.md">Italiano</a> · <strong>Español</strong> · <a href="README.ja.md">日本語</a></p>
<p align="center">Una recompilación de Dynasty Warriors: Gundam 2 para PC con Windows.</p>
<p align="center"><a href="https://github.com/Adeelshah001/DWG2Recomp/releases/latest"><strong>Descargar la última versión</strong></a></p>
<p align="center"><a href="https://ko-fi.com/adeelshah"><img src="kofi-banner.png" alt="Apóyame en Ko-fi" width="300"></a></p>

## Características

- **Menú Recomp:** se abre con L2, LT, el panel táctil del mando de PS5 o F1. Pausa y reanuda la partida, o confirma el reinicio o la salida desde el menú superpuesto.
- **Opciones gráficas:** cambio de resolución en tiempo real entre 720p, 1440p y 2160p, ajuste del campo de visión hasta +100 %, VSync y contador de FPS. La visualización a más de 60 FPS es experimental.
- **Controles personalizados:** puedes reasignar los controles y usar iconos de botones para hasta 8 tipos de dispositivos (PS3, PS4, PS5, Xbox 360, Xbox One, Xbox Series, Switch, teclado).
- **Modo Turbo:** se ha añadido la opción Turbo (+10 %) en la sección Rendimiento del menú Recomp. Aumenta un 10 % la velocidad durante los combates, manteniendo el sonido, los menús, los vídeos FMV y las cinemáticas que se activan bajo determinadas condiciones a velocidad normal. Nota: el modo Turbo es muy experimental y todavía no se ha probado ampliamente en todas las misiones, cinemáticas o temporizadores.
- **Opciones de idioma:** inglés, francés, alemán, italiano y español. Cambia el idioma desde el menú Recomp. Al confirmar, aparece el aviso **Reinicio necesario** y el juego se reinicia directamente en el idioma elegido.
- **Selección del idioma de las voces:** [Requiere la ISO japonesa] Coloca la ISO japonesa en la carpeta `game`. Esto permite seleccionar las voces japonesas (requiere reiniciar). Los vídeos FMV japoneses también están disponibles mediante una descarga adicional directamente desde el menú Recomp.

## Vista previa de las características

<table>
  <tr>
    <th width="50%">Salir del juego desde la pantalla del título</th>
    <th width="50%">Menú Recomp</th>
  </tr>
  <tr>
    <td width="50%"><img src="assets/features/quit-game.png" alt="Confirmación de salida del juego" width="100%"></td>
    <td width="50%"><img src="assets/features/graphics-options.png" alt="Ajustes gráficos dentro del juego" width="100%"></td>
  </tr>
  <tr>
    <th colspan="2">Campo de visión: del valor predeterminado a +100 % (se muestra +50 %)</th>
  </tr>
  <tr>
    <td colspan="2"><img src="assets/features/fov.gif" alt="Demostración del ajuste del campo de visión" width="100%"></td>
  </tr>
</table>

## Requisitos

- Windows 10 u 11, de 64 bits.
- Una CPU x86-64-v3 y una GPU compatible con DirectX 12.
- Tu propia **imagen ISO original de la versión estadounidense para Xbox 360** de Dynasty Warriors: Gundam 2, obtenida legalmente. Esta versión no admite imágenes de otras regiones ni imágenes modificadas.
- Una carpeta local con permisos de escritura y espacio para los datos importados del juego y los archivos temporales de configuración.

No se incluye ningún archivo del juego. No es necesario instalar herramientas de desarrollo ni un SDK por separado. Los requisitos mínimos de hardware aún se están determinando mediante pruebas de rendimiento.

## Inicio rápido

1. Descarga **DWG2Recomp.zip** desde la [última versión](https://github.com/Adeelshah001/DWG2Recomp/releases/latest).
2. Extrae el ZIP completo en una carpeta con permisos de escritura. Mantén juntos todos sus archivos.
3. Si lo deseas, coloca tu ISO compatible de Xbox 360 USA en la carpeta **game** y ejecuta **DWG2R.exe**. Si no se encuentra ninguna ISO compatible, el asistente de configuración te pedirá que la selecciones.
4. Espera a que terminen la importación y la preparación iniciales. Los siguientes inicios reutilizan el juego preparado.
5. Pulsa **L2**, **LT** o **F1** para abrir el menú Recomp.

Guarda la partida desde los menús del juego antes de salir o reiniciar. Las partidas guardadas y los ajustes permanecen en tu instalación local. A partir de la v0.8.2, utiliza **Menú Recomp > Buscar actualizaciones**. Las versiones anteriores utilizan **Help > Check for Updates**. Guarda tu progreso antes de aceptar el aviso de cierre e instalación. Las actualizaciones compatibles conservan el ejecutable preparado o reutilizan las partes compiladas almacenadas en caché. Los cambios en el compilador o en las interfaces compartidas pueden seguir requiriendo una preparación más completa.

## Compilación desde el código fuente

Aquí están incluidos el lanzador, la capa anfitriona, los scripts y los parches del SDK. **No se incluye ningún contenido del juego ni es necesario tenerlo en una copia de trabajo del repositorio**: el ejecutable del juego se genera en el equipo que dispone de una ISO compatible.

- [BUILDING.md](BUILDING.md) - cadena de herramientas, versión específica del SDK ReXGlue y las tres rutas de compilación (solo lanzador, entorno de ejecución local y paquete para jugadores).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) - cómo se integran la recompilación, la caché de preparación y el sistema de actualización.
- [AGENTS.md](AGENTS.md) - la misma información organizada para asistentes de programación con IA.

Mantén tu propia ISO USA obtenida legalmente fuera de Git. No incluyas en los commits datos del juego, código generado del juego, objetos compilados, cachés, partidas guardadas ni registros.

## Crea un fork, compila y publica tus propias actualizaciones

1. **Crea un fork (bifurcación del repositorio) y clónalo.** Selecciona **Fork** en GitHub y clona tu fork. Parte de `main` para obtener el código fuente actual o de una etiqueta de lanzamiento para una versión específica.
2. **Compila y prueba.** Sigue [BUILDING.md](BUILDING.md). El lanzador se compila en Windows sin SDK ni archivos del juego. Para realizar cambios en el código nativo, utiliza la versión específica del SDK ReXGlue, la cadena de herramientas documentada y tu propia copia compatible de Xbox 360 USA. Haz las pruebas en una instalación separada con una copia de una partida guardada.
3. **Configura el actualizador para tu fork.** Establece `UpdateService.Repository` en [launcher/UpdateService.cs](launcher/UpdateService.cs) como `your-account/your-fork`, actualiza la versión del lanzador para tu publicación y vuelve a compilar. Entrega primero a los usuarios de prueba este lanzador configurado para tu fork, de modo que **Buscar actualizaciones** consulte las versiones publicadas en tu fork.
4. **Empaqueta y publica.** Utiliza [la ruta de compilación del paquete para jugadores](BUILDING.md#path-3--player-package) para reunir los archivos portátiles de preparación. Usa el ZIP de la versión del proyecto original como referencia para la estructura y el manifiesto de actualización. Actualmente, el flujo completo de empaquetado de versiones está a cargo de los responsables del proyecto, por lo que ensamblar únicamente la cápsula no genera un ZIP listo para el actualizador. Publica una versión en GitHub en tu fork con una etiqueta más reciente que la versión instalada del fork y adjunta exactamente un ZIP completo para jugadores llamado `DWG2Recomp.zip` o `DWG2Recomp-<version>-player.zip`. Para utilizar el canal de actualización predeterminado, deja desactivada la opción de versión preliminar de GitHub. Incluye el código fuente correspondiente del proyecto y los avisos de licencia, sin incluir archivos del juego ni código generado del juego. Prueba **Buscar actualizaciones** desde una versión anterior de tu fork antes de compartirla.

## Contribuir

Se agradecen los informes de errores, las correcciones y las nuevas funciones; lee primero [CONTRIBUTING.md](CONTRIBUTING.md). En resumen: mantén el contenido del juego fuera del repositorio, conserva el funcionamiento de las partidas guardadas y los ajustes existentes de los jugadores e indica claramente qué has probado en hardware real.

## Licencia

El código fuente original de este proyecto (la capa anfitriona, el lanzador, los scripts y los parches del SDK) se distribuye bajo la **GNU General Public License v3.0**; consulta [LICENSE](LICENSE). Es la misma licencia que utilizan los otros proyectos de recompilación de Xbox 360 en los que se basa este trabajo.

Creado con [ReXGlue](https://github.com/rexglue/rexglue-sdk), que se basa en [Xenia](https://github.com/xenia-project/xenia). Los componentes de terceros incluidos conservan sus propias licencias (BSD-3-Clause, MIT y otras); consulta los [avisos de licencia](THIRD_PARTY_LICENSE.txt). Estos avisos son obligatorios y se aplican a cualquier compilación que distribuyas.

Este es un proyecto de aficionados no oficial. El juego original, el logotipo y las marcas pertenecen a sus respectivos titulares de derechos. Este proyecto no concede derechos sobre el contenido original del juego ni distribuye aquí código, recursos o ejecutables del juego.
