# Preferencias

Abre **Edit → Preferences**. Cambiar de categoría conserva los cambios pendientes. **Apply** guarda sin cerrar, **OK** guarda y cierra, y **Cancel** descarta los cambios desde el último Apply.

## General

- **Language:** elige el idioma de la interfaz; reinicia Perastage para aplicarlo.
- **Units:** elige las unidades de distancia y peso. Los cambios se aplican inmediatamente.
- **Updates:** **Check on startup (recommended)** comprueba las actualizaciones como máximo una vez cada 24 horas. Puedes ocultar los recordatorios de una versión concreta. **Manual only** desactiva la comprobación al iniciar; **Help → Check for Updates** permite comprobarlas cuando quieras.

En instalaciones directas, GitHub solo avisa de versiones estables que cambian el primer o segundo número de versión. Microsoft Store gestiona las actualizaciones de su edición. **Ayuda → Buscar actualizaciones** abre la tienda u ofrece su página oficial si no se puede abrir la aplicación.

Selecciona italiano o portugués de Brasil en **Idioma** y reinicia para cambiar la interfaz y la ayuda sin conexión.

### Caché

Elige un tamaño, introduce un valor personalizado en MiB o selecciona Sin límite. El valor inicial es 5 GB. LRU elimina primero las entradas que llevan más tiempo sin usarse. FIFO elimina primero las más antiguas por fecha de creación. Ambas opciones intentan dejar la ocupación en torno al 90 %. Dejar de almacenar en caché conserva las entradas y omite las escrituras que superarían el límite. Al pulsar Aplicar también se hace efectivo un límite menor. Puedes desactivar los avisos del registro.

**General → Caché** muestra la ubicación de solo lectura y el espacio ocupado.
**Abrir carpeta de caché** abre la carpeta en el gestor de archivos del sistema.
**Vaciar caché...** pide confirmación y elimina inmediatamente las cachés
regenerables de Perastage, independientemente de Aplicar, Aceptar o Cancelar.
La geometría se regenera cuando hace falta y el catálogo GDTF vuelve a descargarse
cuando hay conexión. Se conservan la configuración, los registros, las
credenciales, las bibliotecas, los archivos GDTF, los diccionarios y los proyectos.
Si algún archivo no puede eliminarse, Perastage informa del fallo y actualiza el
tamaño mostrado. Las cachés persistentes se guardan en `cache/` dentro de los
datos de aplicación del usuario, en lugar de junto a los archivos originales.

## Importación

**Rider Import** controla **Auto patch after import**, las capas automáticas por posición o tipo de luminaria, y las alturas, posiciones y márgenes LX predeterminados. Los campos de distancia siguen las unidades elegidas. Consulta [Create from text](create-from-text.md).

## Visores

### 3D Viewer

Elige la presentación y **Performance → Model detail**:

- **Standard** (predeterminado) equilibra detalle y rendimiento.
- **Low** simplifica los modelos pesados con mayor intensidad.
- **High** muestra todo el detalle disponible del modelo original.

**Use a simplified proxy while navigating** es una opción independiente y desactivada por defecto. Simplifica temporalmente las luminarias no seleccionadas al navegar rápido y después restaura el detalle elegido. Los cambios se aplican en el siguiente redibujado, sin reabrir el proyecto. La geometría original, los recursos GDTF, los símbolos 2D y la geometría exportada se conservan.

### Selección y movimiento

En Visores, invertir el desplazamiento vertical 2D está desactivado inicialmente. Solo cambia el desplazamiento vertical con el ratón, sin afectar al zoom ni al movimiento de objetos.

Elige qué tipos de objeto desplazan su grupo raíz durante las transformaciones con ratón, Console y Magnet. Los trusses agrupados mueven su grupo por defecto; luminarias, soportes/motores y objetos de escena se mueven de forma independiente. Seleccionar directamente un grupo lo mueve entero. La edición en tabla solo afecta al objeto editado.

**Show anchor references while moving or inserting elements** muestra anclajes compatibles de Magnet al mover o insertar. Estas guías no forman parte de la escena ni de la exportación. Cambiar las preferencias de movimiento no modifica la jerarquía ni marca el proyecto como editado.

### Puntos de enfoque

**Orientación automática** usa por defecto **Solo aparatos convencionales**.
Este modo admite Pan o Tilt virtual y excluye aparatos con Pan o Tilt físico
por DMX. **Todos los aparatos compatibles** también orienta la articulación
física. **Desactivado** recupera la vista original y conserva las asignaciones.

La rotación del modelo completo está desactivada por defecto. Requiere una
dirección de haz fiable y puede girar los componentes de montaje. Respeta los
límites físicos de movimiento.

Las **Líneas de enfoque** se pueden ocultar, mostrar para la selección o
mostrar para todos los enlaces visibles. El ámbar indica que el haz puede
no alcanzar el objetivo. Las líneas son guías del visor. Los símbolos
técnicos mantienen su orientación de montaje. En Propiedades del objeto,
**Orientación de enfoque** muestra el estado y los ángulos calculados.

MVR y PSTG conservan las matrices de montaje, los recursos GDTF y las
referencias de enfoque originales. Otras aplicaciones pueden interpretar
los puntos de enfoque de otro modo.

## Interfaz

### Tablas

Abre **Preferencias → Interfaz → Tablas** y elige una tabla. Marca las
columnas que quieras mostrar, ordénalas con **Subir** y **Bajar** y define
sus anchos en píxeles lógicos. La vista previa muestra los encabezados
visibles. Conserva al menos una columna visible. Capas siempre muestra el nombre.

El selector encima de la tabla cambia de perfil al instante. El engranaje
permite configurar columnas, guardar un perfil, gestionar perfiles y restaurar
los valores predeterminados. **Predeterminado** restaura la vista original,
**Todas** muestra todas las columnas y **Básico** ofrece una vista más compacta.

Puedes guardar hasta cinco perfiles con nombre por tabla. Los cambios forman
un diseño **Personalizado**. Usa **Actualizar perfil** para sustituir el
guardado o **Guardar como** para crear otro. Cambiar de perfil sustituye
el diseño de trabajo. Restablecer conserva los perfiles guardados. Las
preferencias se mantienen entre proyectos. La impresión y CSV conservan
su propia selección, incluidas las columnas ocultas.

### Imprimir tablas y exportar CSV

En **Archivo → Imprimir tabla** o **Exportar CSV**, la tabla activa aparece marcada. Con una tabla puedes elegir y ordenar columnas. Si marcas varias, se incluyen todas las filas, incluso las ocultas en el visor, y todas las columnas exportables. **Seleccionar todo** incluye las siete tablas. Cada tabla empieza en una página nueva al imprimir. Para varios CSV, elige una carpeta y revisa qué archivos se sustituirán. Cada tabla genera un archivo UTF-8 separado por comas.

## Formatos

### Recursos GDTF

Las preferencias GDTF gestionan las credenciales de Share. Perastage guarda
automáticamente los símbolos Top/Front/Side/Bottom de la luminaria completa en
PSTG. Guarda el proyecto para conservarlos, incluidas las sustituciones del
usuario; no se convierten en recursos GDTF ni MVR. El editor permite inspeccionar
los SVG originales de cada Model y conserva sus bytes y offsets. La edición
explícita de propiedades físicas sigue disponible.

### Importación / exportación MVR

**Cerrar automáticamente la ventana de descarga de GDTF al finalizar** está desactivado de forma predeterminada, también en instalaciones existentes. La cola conserva los estados, colores, progreso y resumen finales hasta que pulses **Aceptar** o cierres la ventana; entonces continúa la importación. Activa esta opción para continuar automáticamente. Durante las descargas, **Cancelar** o el botón de cierre solicita la cancelación: se conservan las descargas completadas y las luminarias restantes usan las alternativas existentes. La preferencia se guarda entre reinicios y es independiente de las credenciales de GDTF Share.

**Truss geometry export mode** ofrece:

- **Standard MVR representation** (predeterminado): conserva las referencias a símbolos importados cuando es posible.
- **Direct Geometry3D for truss symbols:** expande las referencias a símbolos de truss para aplicaciones que necesitan geometría directa.

Ambas generan MVR compatible con 1.6. Guardar el proyecto conserva la representación estándar. Las opciones de importación se describen en [Abrir archivos MVR](opening-mvr-files.md).

La exportación normal siempre usa MVR canónico y coincide con `scene.mvr` de PSTG para el mismo estado de escena. Para crear un archivo alternativo, activa **Usar la exportación de compatibilidad para este archivo** en el diálogo de exportación y elige la representación. La preferencia guardada sugiere esa elección; no activa la compatibilidad automáticamente. Geometry3D directo expande las referencias Symbol/Symdef de los trusses sin modificar la escena del proyecto ni sus identificadores.
