# Cambios

<!-- Notas de versión en español. Las mismas versiones y las mismas líneas que CHANGEMENTS.md, en el mismo orden. Categorías: Novedades, Mejoras, Corrección de errores, Rendimiento, Interfaz. -->

## Version 1.49.0
### Novedades
- Tres idiomas: todo SublyCount está en francés, inglés y español. También el instalador, la extensión, la ayuda y las notas de versión.
- Idioma automático: en el primer inicio, SublyCount usa el idioma de Windows. Si no está disponible, se queda en francés.
- Ajuste Idioma: elige tu idioma a mano en los ajustes o sigue el de Windows. El cambio es inmediato, sin reiniciar.
### Mejoras
- Números: el separador de miles sigue el idioma, en la aplicación y en OBS. El número exacto no cambia.
- YouTube Studio en español: la lectura del contador también reconoce una página en español.

## Version 1.48.0
### Novedades
- Notas de versión: después de una actualización, una pequeña ventana muestra lo que ha cambiado. Aparece una sola vez por versión.
- Historial de versiones: todas las versiones están en Ajustes, línea Actualizaciones. No hace falta internet.
### Corrección de errores
- Pausa de OBS olvidada: el ajuste "Mostrar los números en OBS" volvía solo después de reiniciar. Ahora se guarda y el estado en pausa se muestra arriba.
- Datos del día: al iniciar, los datos de ayer se mostraban como los de hoy hasta la primera lectura.
- Ventana elegida a mano: salir de SublyCount o desconectar la cuenta cerraba toda la ventana del navegador, con tus otras pestañas. Ahora queda abierta.
- Reapertura del navegador: no funcionaba si la extensión había abierto las páginas o si la cuenta se acababa de conectar.
### Rendimiento
- Animación oculta: seguía activa cuando abrías los ajustes durante un cambio de número.
- Espacio en el disco: el instalador descargado por una actualización se borra en el siguiente inicio.

## Version 1.47.0
### Novedades
- Seis navegadores: Brave, Chrome, Edge, Opera, Vivaldi y Firefox se encuentran por el registro de Windows. Firefox aparece como no compatible.
- Reapertura del navegador: si se cierra mientras la aplicación está abierta, se vuelve a abrir solo, con una espera que aumenta.
### Mejoras
- Cortes visibles: la falta de internet y la sesión de Google caducada se muestran con claridad. Las páginas se reanudan después de un corte o una suspensión.
- Menos recargas: una página de Studio que sigue recibiendo datos ya no se recarga para comprobarla.
- Cierre completo: todos los procesos de la aplicación se detienen al salir, enlaces incluidos.
### Rendimiento
- Ventana inmediata: aparece enseguida con el último número conocido, marcado "actualizando". El resto se prepara mientras tanto.
- OBS más ligero: OBS recibe un mensaje solo cuando cambia un número, en vez de preguntar tres veces por segundo.
- Lectura más ligera: un número nuevo llega en menos de un segundo. La página se comprueba cada 3 segundos, con menos trabajo para el navegador.
- Vista y animación: la vista cerrada vuelve a un tamaño pequeño y libera su memoria. La animación del número necesita menos cálculo y se detiene al minimizar la ventana.

## Version 1.46.0
### Mejoras
- Nombre del archivo: el archivo de descarga lleva ahora el nombre y la versión, `SublyCount-1.46.0.exe`. La versión también está escrita arriba en el instalador.
- Registro: anota el tiempo del primer número en cada inicio.
### Rendimiento
- Inicio más corto: el navegador trabaja incluso antes de que aparezca la ventana, y el primer número se confirma el doble de rápido.

## Version 1.45.0
### Corrección de errores
- Cerrar y volver a abrir: las páginas vuelven enseguida. La extensión las bloqueaba durante 20 segundos.
- Abrir durante el cierre: volver a abrir SublyCount mientras se cierra funciona ahora a la primera.
- Inicio sin red: las páginas se recargan solas si el PC arranca sin internet.
### Rendimiento
- Navegador ya abierto: la extensión recibe el aviso en cuanto se inicia la aplicación, y la ventana se integra antes de que cargue YouTube Studio.
- Lectura del número: se lee en cuanto aparece, sin esperar a que la página termine de cargar.

## Version 1.44.0
### Rendimiento
- Navegador cerrado: se abre enseguida con tu página, sin los 11 segundos de espera.
- Páginas de YouTube Studio: entran en la aplicación mientras cargan, las dos al mismo tiempo.

## Version 1.43.3
### Mejoras
- Ventana de la extensión: ahora dice que el nombre del último suscriptor público se envía a la aplicación, en este PC.
- Página del proyecto: las imágenes se han rehecho con la versión actual.

## Version 1.43.2
### Mejoras
- Actualización automática: activada con las novedades de la 1.43. Instálala a mano una vez.

## Version 1.43.1
### Corrección de errores
- Contador en espera: después de una actualización con el navegador cerrado, el contador podía quedarse en espera. La aplicación reinicia la extensión sola.

## Version 1.43.0
### Novedades
- Último suscriptor público: aparece en lugar de la última actualización. La extensión 2.16 también lee la tarjeta "Suscriptores recientes" de YouTube Studio.
### Interfaz
- Hora de lectura: pasa debajo del número.

## Version 1.42.1
### Novedades
- Actualización automática: esta versión está firmada. Instálala a mano una vez, las siguientes se propondrán en la aplicación.

## Version 1.42.0
### Novedades
- Animación en OBS: las cifras giran con cada suscriptor ganado o perdido, como en YouTube Studio.
### Mejoras
- Fuente de OBS: se recarga sola después de una actualización de la aplicación.

## Version 1.41.0
### Novedades
- Nuevo instalador: actualización, reparación, desinstalación y vuelta atrás si hay un error.
- Actualizaciones firmadas: la aplicación las busca, si la versión publicada contiene la clave.

## Version 1.40
### Rendimiento
- Aplicación reescrita en C++: ya no usa .NET, para ocupar menos memoria.
### Interfaz
- Ajustes más sencillos: una línea por ajuste.
