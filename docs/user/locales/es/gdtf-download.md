# Descargar GDTF

Utiliza **Tools → Download GDTF** para buscar y descargar perfiles de luminarias de GDTF Share. Cargar el catálogo en línea y descargar perfiles requiere una cuenta de GDTF Share y conexión a Internet.

**GDTF seleccionado** muestra fabricante, modelo y modo DMX. Selecciona una fila para ver el **ID de revisión** en los detalles. Al terminar la descarga se propone el nombre de GDTF Share o, si falta, uno basado en el fabricante y el modelo. El campo de archivo del modelo muestra el nombre del paquete. Cambiar el modo conserva el archivo. Al exportar a MVR se añaden sufijos si coinciden los nombres. Conserva el PSTG para mantener la procedencia.

En **Preferencias → GDTF** puedes elegir la prioridad de las revisiones, la precisión de las coincidencias, la revisión y el nivel de detalle. Se prefiere la última revisión compatible. El filtro de fabricante excluye los perfiles de procedencia desconocida. El mismo número de canales no garantiza la compatibilidad del modo. La caché temporal se puede consultar sin conexión durante menos de 24 horas. Los perfiles de proyectos y bibliotecas no caducan.

Al guardar el proyecto se recuerdan por defecto las sustituciones validadas y confirmadas explícitamente para un único modo. Se respetan las asignaciones existentes del diccionario. Puedes desactivar esta opción. Powered by [GDTF](https://gdtf-share.com/).

## Buscar un perfil

1. Abre **Tools → Download GDTF**. Si hay un catálogo en caché válido, se abre inmediatamente; en caso contrario, inicia sesión para cargarlo. Cancelar este inicio de sesión cancela la operación.
2. Busca por fabricante, luminaria, UUID, revisión o nombre de modo DMX. Todas las palabras deben coincidir, en cualquier orden; los filtros Manufacturer y Fixture acotan los resultados.
3. Selecciona una revisión y revisa su autor, fechas, tamaño, identificadores y modos DMX con el número de canales que ocupan antes de descargar.
4. Descarga el perfil y comprueba la definición y el modo de la luminaria en el proyecto o diccionario.

## Consulta en caché y sin conexión

Un catálogo reciente se reutiliza durante dos horas. Los datos antiguos se actualizan en segundo plano mientras puedes seguir consultándolos; si falla la actualización, los resultados en caché siguen disponibles. La consulta en caché funciona sin conexión y sin iniciar sesión. Las descargas requieren autenticación en línea y esperan a que termine una actualización en curso.

Una descarga fallida o cancelada conserva el perfil que ya exista en el destino.

## Credenciales y perfiles locales

Las contraseñas se guardan en el almacén seguro de credenciales del sistema operativo cuando está disponible. Si no lo está, Perastage avisa y permite utilizar las credenciales para la operación actual sin guardar la contraseña. Puede ser necesario introducirla de nuevo en otra sesión. El nombre de usuario puede recordarse como ayuda para iniciar sesión.

Utiliza **Tools → Edit dictionaries** para gestionar las asignaciones de perfiles y **Tools → Open user library folder** para localizar contenido local. Consulta los [problemas con credenciales](troubleshooting.md#credenciales-de-gdtf-share) si no se conservan las contraseñas.

## Resolver perfiles al importar un MVR

El diálogo MVR/App/Download se mantiene. Download abre la cola con sugerencias
seguras y los perfiles MVR o de la aplicación disponibles como alternativa.
Seleccione una fila para revisar revisiones y advertencias, incluso después de
una descarga correcta. **Aceptar** permanece habilitado mientras la cola está
inactiva: procesa las selecciones pendientes y cierra cuando terminan. Se deshabilita
durante el análisis y las descargas. Los nuevos errores o selecciones sin resolver
mantienen la ventana abierta para revisarlos. No hay un botón Aplicar separado.
Las selecciones aceptadas se aplican a todas las instancias de ese tipo.

Elegir **Download** solicita el archivo del repositorio cuando el modelo coincide
sin ambigüedad, aunque el nombre del modo sea distinto. Por ejemplo, `DMX Mode`
no impide descargar ELP PAR con los modos `Basic` y `Compact`. El modo DMX se asigna automáticamente tras descargar, sin selector ni confirmación
de compatibilidad. Se utiliza, por orden: el nombre indicado en el MVR (ignorando
mayúsculas, espacios y puntuación), un modo único con el número de canales del
perfil original y, si ese número es desconocido, un modo único deducido de la
separación repetida e igual del patch. Los detalles indican la información utilizada.
Elegir otro candidato o buscar en el catálogo completo usa la misma asignación
automática; si faltan modos en el catálogo, se leen del paquete descargado.

Si coinciden el fabricante y el modelo, la cola puede ignorar indicaciones
de embalaje como `Boxed` y proponer un modo con un canal adicional si el
patch lo respalda. La separación repetida se mide en cada universo por separado.
Un solo intervalo puede respaldar un perfil con un único modo. Revise la propuesta
antes de pulsar **Aceptar**. Las direcciones DMX se conservan.

Si la consola añade el modo DMX al nombre de una familia, la cola puede proponer una variante óptica que coincida en fabricante, modo y número de canales. Para un modo numérico como `8` con ocho canales, se prefiere el modo nativo frente a una emulación identificada como tal. Revisa las funciones de los canales antes de aceptar. Con la preselección activada, si hay empate entre modelos o modos compatibles, la cola elige uno de forma estable y muestra un aviso de revisión. Puedes cambiarlo antes de aceptar.

Al seleccionar una revisión del catálogo se carga su GDTF. Los selectores de modo se desactivan durante la descarga y validación. Elige un modo del archivo o cambia de fuente antes de pulsar **OK**. La cola reutiliza las descargas y elimina las copias sin usar al cerrarse. Si el nombre termina en una anotación de lente, se puede proponer una revisión cuando coinciden fabricante, modelo base, modo y número de canales.

Si no se puede proponer un modo, el archivo queda descargado y se mantienen seleccionados
el perfil y los modos originales del MVR. La fila explica el motivo; **Aceptar**
permite continuar sin elegir un modo. **Elegir modo DMX...** queda como ajuste manual
opcional. Varios modos importados se conservan en lugar de sustituirlos por uno solo.

Cada fila tiene casillas exclusivas **MVR**, **Perastage** y **Archivo seleccionado**.
Los orígenes no disponibles están deshabilitados. MVR conserva los modos importados;
Perastage utiliza un perfil disponible de la biblioteca; Archivo seleccionado
recupera la última elección descargada o local. Volver al descargado reutiliza su
paquete validado. **Descargado; idéntico al MVR original** indica que se han comparado
los bytes del archivo descargado y del perfil original y coinciden exactamente;
el nombre o FixtureTypeID compartidos no demuestran que los archivos sean iguales.

**Buscar en GDTF Share...** reutiliza el navegador completo. **Cargar GDTF local...**
valida el archivo y copia el perfil a los recursos de la importación sin modificar
el original. Los perfiles locales compatibles también reciben el modo automáticamente
si los datos importados permiten identificarlo. En otro caso se ofrece la elección
manual. Revise las diferencias de modelo, modo y huella.
También puede seleccionar explícitamente un perfil alternativo disponible.

El cierre automático solo se configura en **Preferencias → MVR Import/Export**
y sigue desactivado por defecto. Al activarlo, las selecciones seguras completadas
continúan la importación; las ambigüedades y los errores permanecen visibles.

La cola muestra actividad del catálogo y del acceso, tiempo transcurrido, progreso
por tipo de luminaria y bytes descargados. Verde indica descarga, reutilización o
selección local correcta; ámbar indica perfil original del MVR o alternativa de la
aplicación; rojo indica error o perfil sin resolver.

Los candidatos muestran todos sus modos y canales disponibles. Los datos ausentes
se indican como no disponibles, en lugar de cero canales, y se actualizan al leer
el paquete descargado. Los detalles muestran el modo importado y su consumo conocido.
La deducción del patch exige al menos dos intervalos adyacentes iguales en el mismo
universo, sin direcciones duplicadas o inválidas ni fixtures de otro tipo intercalados.
No sustituye un número de canales original conocido ni resuelve empates entre modos
con igual consumo. Los huecos pueden incluir canales libres y un consumo igual no
garantiza las mismas funciones DMX.

**Cancelar**, **Escape** y cerrar la ventana detienen la cola y continúan la
importación con los perfiles y modos originales del MVR para todas sus filas.
Se descartan todas las sustituciones de la cola, incluidas las descargas terminadas
y las selecciones locales. **Aceptar** confirma los resultados.

**Aceptar** también reintenta las descargas fallidas. Para continuar con un perfil
original tras un fallo, seleccione su origen **MVR** y pulse **Aceptar**. Cancelar la
autenticación detiene los intentos pendientes sin repetir el diálogo de acceso por fila.

La coincidencia equilibrada puede inferir un modo DMX compatible. Las filas naranjas distinguen los modos inferidos de las decisiones pendientes. En las preferencias GDTF puedes desactivar la inferencia o actualizar el catálogo en cada solicitud. Para lectores MVR estrictos, guarda primero un PSTG y elige **Omitir UserData extendido** al exportar. Esa copia excluye los bloques con datos de proveedores, incluidos los de terceros.

En la tabla de aparatos o en los visores 2D y 3D, selecciona aparatos editables y elige **Buscar sustitución en GDTF Share...** en el menú contextual. Revisa cada perfil y modo. **Listos** indica elecciones validadas pendientes de confirmación. Cancelar conserva los originales. Las direcciones, los breaks y las conexiones incompatibles impiden sustituir ese aparato. Puedes deshacer el lote en un paso.
