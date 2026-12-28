# Vistas

Utiliza 3D para comprobar relaciones espaciales y orientaciones, y 2D para revisar planos, posiciones y legibilidad. Muestra los visores ocultos desde **View**.

## Navegador de escena

Abre **Ver → Navegador de escena** para mostrar el panel acoplable. **Capas**
conserva los controles de visibilidad y capa activa. **Clases**, **Grupos** y
**Posiciones** incluyen búsqueda y un menú **Acciones**. La búsqueda solo
cambia las filas del panel y conserva los antecesores en el árbol de grupos.

Cada pestaña tiene iconos para añadir, renombrar, eliminar y abrir **Acciones**. En Grupos, el botón de eliminar desagrupa y conserva los objetos. Elige **Ver miembros...** en Acciones para consultar nombres, tipos y UUID. El resumen de un grupo también incluye los miembros de los grupos anidados.

Usa **Asignar selección de escena** para asignar una clase o posición de cuelgue
MVR. Selecciona **Sin clase** o **Sin asignar** para quitar esa relación.
**Seleccionar miembros** sustituye la selección de escena por los miembros
editables. Los nombres pueden repetirse. Comprueba el UUID de la definición
seleccionada. Reasigna o desvincula los miembros antes de eliminar una
definición. Las referencias MVR conservadas pueden impedir su eliminación.
En las vistas de datos, el preajuste **Organización** muestra **Clase** y
**Grupo padre**. Haz doble clic en **Clase** o **Posición de cuelgue** para asignar
por UUID. **Grupo padre** muestra el padre inmediato.

El menú de grupos permite seleccionar el grupo, sus hijos directos o sus
objetos descendientes. **Desagrupar** conserva las posiciones y mueve el
contenido al padre del grupo. **Quitar selección de escena de los grupos**
devuelve los objetos seleccionados a su capa conservando sus posiciones en
la escena. Las operaciones de grupo mantienen la capa de los objetos.

Rigging calcula los totales por UUID de posición. Si los datos antiguos son
ambiguos, los totales afectados no están disponibles y las cargas automáticas
se conservan. Usa **Resolver peso adicional…** para asignar un peso antiguo a
una posición. Las cargas manuales se conservan.

En Capas, **Sin capa** se mantiene en primer lugar. En su menú de acciones puedes **Mostrar todas las capas** u **Ocultar todas las capas**, incluida Sin capa. Ambas acciones se pueden deshacer.

Usa **Mostrar toda la escena** en cualquier pestaña del Navegador para quitar también el filtro por tipo de fixture del Resumen. **Ocultar toda la escena** oculta todas las capas.

Usa el ojo de **Visible** para mostrar u ocultar una capa. Usa el candado de **Editable** para bloquearla o desbloquearla. Si está oculta o bloqueada, su nombre se atenúa. También puedes usar ambos controles desde el menú contextual de la capa.

Capas, Clases y Posiciones muestran controles separados de **Visible** y **Editable** en las definiciones reales. Desde **Acciones** también puedes actuar sobre todas las definiciones de la pestaña o toda la escena. Mostrar toda la escena borra el filtro de tipos de luminaria del Resumen. Desbloquear la escena conserva la visibilidad. Los filtros de los visores interactivos son independientes de la visibilidad configurada en un Layout.

Visible y Editable son las dos primeras columnas por defecto en Capas, Clases y Posiciones. El ojo de **Resumen – Luminarias** controla la visibilidad por tipo. Los objetos visibles bloqueados se pueden seleccionar e inspeccionar. Sus controles de movimiento quedan ocultos y Position Tool muestra sus coordenadas en modo de solo lectura.

En Grupos, usa el ojo y el candado junto al detalle del grupo seleccionado para cambiar sus propios estados. El detalle indica las restricciones heredadas. Las filas como **Sin clase** y **Sin asignar** tienen las celdas de acceso vacías.

## Navegar y revisar

En 3D, arrastra para orbitar, usa Shift y arrastre o el botón central para desplazar, y la rueda para acercar o alejar. Haz clic derecho y elige **Render style** para cambiar la presentación, incluido el color por tipo, capa o universo.

En 2D, arrastra sobre un espacio vacío para desplazar y utiliza la rueda para acercar o alejar. Selecciona elementos para comprobar sus filas en Fixtures, Trusses, Supports y Objects. Haz doble clic en una celda de una selección múltiple para editar esa columna en las filas seleccionadas.

## Herramienta de posición

Abre **View → Position Tool** en el espacio de trabajo 2D o 3D. Puedes acoplar, separar, redimensionar u ocultar el mismo panel; su posición y visibilidad se guardan con el espacio de trabajo. Sin selección, los campos están desactivados.

Los campos X, Y y Z comparten una sola fila de ancho flexible en un panel de altura compacta.

El panel aparece por defecto debajo de Summary, en la columna derecha de las vistas 2D y 3D. Las flechas de cada eje desplazan cada destino efectivo 1 mm por pulsación en métrico o 0,01 pies en imperial, conservando las diferencias y la precisión almacenada. Cada pulsación se puede deshacer.

X, Y y Z son coordenadas absolutas del punto de inserción en el mundo. Edita un campo y pulsa Intro o sal del campo para aplicarlo; los demás ejes, la rotación y la escala se conservan. Escape cancela la edición pendiente. Cada edición completada crea un paso de Deshacer. Las entradas vacías o no válidas no mueven nada.

En una selección múltiple se muestran las coordenadas comunes y se dejan vacías las que difieren. Introducir un valor asigna esa coordenada absoluta a cada destino efectivo por separado. Los hijos agrupados siguen las preferencias de **Selection & Movement**.

Pequeños cuadrados rojos indican los puntos de inserción efectivos en las vistas Superior, Inferior, Frontal y Lateral del visor 2D interactivo. Mantienen su tamaño en pantalla y no aparecen en capturas, planos impresos ni exportaciones. No hay indicadores en 3D.

Las unidades siguen **Preferences → Units**: metros con tres decimales o el formato imperial existente en pies. Se aceptan sufijos de unidad y entradas en pies/pulgadas. El redondeo visual no cambia las posiciones guardadas.

## Mover y seleccionar

- **Drag Move** permite arrastrar la selección con el botón izquierdo; está desactivado por defecto.
- **Axis Lock** restringe el movimiento. Al desactivarlo, permite movimiento libre en 2D o sobre un plano orientado a la cámara en 3D.
- **Local Axes** cambia los ejes de transformación del visor.
- **Magnet** ajusta a anclajes compatibles al mover o insertar elementos.
- En 3D, al pasar el ratón o hacer clic se tiene en cuenta por defecto solo la categoría de la tabla activa. Por ejemplo, con la tabla de aparatos activa, un truss que se cruza en pantalla no impide seleccionar el aparato.
- **Cross-table Actions** permite que las herramientas del visor actúen sobre tipos de objeto fuera de la tabla activa; está desactivado por defecto.

El movimiento agrupado sigue las [preferencias de selección y movimiento](preferences.md#selección-y-movimiento). Revisa la posición final en ambas vistas y utiliza Undo si es necesario.

Consulta [Atajos y barra de comandos](shortcuts-and-command-bar.md) para teclado, ratón y Console. Para páginas imprimibles, utiliza [Layouts y PDF](layouts.md).

## Alinear objetos de escena

Use la barra **Alineación** del espacio 2D o 3D. Seleccione al menos dos destinos efectivos en los visores o las tablas. Elija **Extremos**, **Primero seleccionado** o **Último seleccionado** y pulse **Alinear arriba**, **Alinear abajo**, **Alinear a la izquierda**, **Alinear a la derecha**, **Centrar horizontalmente** o **Centrar verticalmente**. La referencia primero/último sigue el orden de selección entre tipos y permanece fija. Quitar y volver a seleccionar un objeto lo convierte en el más reciente. Las selecciones masivas nuevas siguen el orden estable de UUID; ordenar las tablas conserva el orden anterior.

En 2D, X, Y y Z indican el plano de la vista (XY superior, XZ frontal, YZ lateral). En 3D activa un eje para mover en línea o dos para mover en ese plano. Sin ejes o con los tres, desactiva el bloqueo de ejes para arrastrar libremente en el plano de la pantalla. El imán respeta las restricciones. Si ves el plano de canto, orbita. Alinear conserva la tercera coordenada, la rotación y la escala. Sin dos ejes activos se conserva el último plano de alineación, inicialmente XY. Las vistas estándar pueden cambiarlo. Al desplazar la cámara se usa la profundidad bajo el puntero al iniciar el gesto o, sobre el fondo, la del objetivo.

Cada alineación con cambios crea un paso de Deshacer; repetirla sin cambios no crea historial. En el modo de límites geométricos, si falta geometría física, se cancela toda la operación: el diagnóstico identifica el UUID/recurso. Los motores ficticios sin geometría física no admiten alineación por extremos. La alineación de Layout no está incluida.

Elige **Alinear usando límites geométricos** (predeterminado) para alinear bordes y centros físicos, o **Alinear usando puntos de inserción** para alinear los orígenes mundiales. Estos dos iconos son exclusivos y funcionan con todas las referencias y planos. Con referencia Primero/Último y puntos de inserción, Izquierda/Derecha/Centrar horizontalmente alinean la misma coordenada horizontal; Superior/Inferior/Centrar verticalmente, la vertical. Extensiones usa el mínimo/máximo de los puntos o su punto medio para centrar. Los grupos usan su propio origen mundial y desplazan juntos a sus descendientes. Este modo no necesita geometría y se elige explícitamente; nunca se activa automáticamente si faltan límites físicos.

## Cotas persistentes

Abre **Herramienta de cotas** junto a las herramientas de medición. El botón principal reutiliza el último tipo, que inicialmente es Alineada. La flecha y **Herramientas → Cotas** permiten elegir Horizontal, Vertical o Alineada, gestionar cotas o convertir una medición confirmada. Haz clic en ambos extremos, desplaza la línea y confirma con otro clic. Mantén Ctrl para ajustar un extremo al centro de un objeto. Pulsa Escape para cancelar.

Usa **Gestionar cotas…** para abrir la tabla, incluidas las cotas ocultas. Con esa pestaña activa o con las acciones entre tablas habilitadas, puedes seleccionar cotas en 2D y 3D. En 2D, arrastra los extremos o el controlador central. En 3D, edita las coordenadas en **Propiedades del objeto**. Al editar la distancia se conserva el punto A y se ajusta el B. Puedes copiar, pegar, duplicar, eliminar y deshacer los cambios.

Las cotas nuevas se crean en la capa activa y se pueden reasignar desde la tabla o las propiedades. Las capas bloqueadas protegen la edición. Controla la visibilidad por separado en 2D, en **Ver → Mostrar cotas en 3D** y en las propiedades de cada vista de Layout. Las cotas visibles se incluyen en el PDF correspondiente. Se guardan en PSTG y quedan fuera del intercambio MVR.

## Etiquetas dinámicas de luminarias

En el editor de etiquetas, elige los valores del proyecto o la selección y la vista superior, frontal, lateral o inferior. Marca cada campo y selecciona su fila para ajustar fuente, contorno y posición. Puedes arrastrarlo en la vista previa. Los campos nuevos empiezan ocultos y se omiten los valores ausentes.

Puedes mostrar nombre, ID numérico, ID MVR original, número de unidad, tipo, fabricante, categoría, dirección DMX, modo, ocupación del primer bloque DMX, capa, clase, grupo inmediato, posición, punto de enfoque, función, filtro de color, peso y consumo. Edita **Función** en Propiedades o en la columna opcional de luminarias. El filtro muestra el color MVR en hexadecimal, independiente del color del plano, sin identificar gelatinas comerciales.

En Layout prevalece el perfil sobre el proyecto, después la vista y finalmente la luminaria de esa vista. Los campos nuevos requieren un lector de presentación versión 5.

Haz clic derecho en una luminaria de la vista 2D, 3D o la tabla para editar las etiquetas. Intro confirma el valor sin cerrar el editor. La rotación de cada campo se mide en grados positivos en sentido antihorario alrededor de su anclaje. El zoom automático incluye todos los textos. La rueda y el arrastre con el botón central lo desactivan sin modificar las posiciones. Usa **Ajustar vista** una vez o reactiva **Zoom automático**.

## Colocar y editar

En **Capas**, haz doble clic en la columna de capa activa. La marca verde indica dónde se crearán los objetos y las cotas. Seleccionar filas no cambia ese destino. Ctrl/Cmd o Mayús permite seleccionar varias capas. Al eliminarlas borras también su contenido. Deshaz el lote en un paso.

Al colocar un elemento, escribe las coordenadas absolutas en las unidades actuales, por ejemplo `-6,5; 3; 12`, y pulsa Intro para omitir el ajuste. Esc borra el campo y, si está vacío, cancela. Haz doble clic en una luminaria para editar nombre, capa, ID y dirección. En la tabla, activa una celda para editar las filas seleccionadas. Un objeto protegido impide la edición conjunta.

En **Puntos de enfoque**, activa el movimiento por arrastre para mover un marcador desbloqueado. Asigna el punto a las luminarias en **Propiedades del objeto → Organización**. En **Vídeo**, selecciona una pantalla paramétrica para editar ancho, alto y fondo en Propiedades. Las fuentes se guardan como datos sin reproducción. Algunos dispositivos importados son de solo lectura.
