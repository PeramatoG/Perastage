# Layouts y PDF

Los layouts organizan las vistas de escena y la información complementaria en páginas imprimibles.

Activa **Ajustar a la rejilla** en la barra de Layout para mover o redimensionar marcos por pasos sobre el papel. Al mover varios elementos, el primero seleccionado sirve de referencia y los demás conservan su posición relativa. Haz clic en una zona vacía del papel y cambia **Paso de rejilla** en **Propiedades**. Cada página guarda su propio paso, de 2 mm por defecto.

## Preparar una página

1. Abre **View → Layout Views → Layout Mode View**. Si es necesario, muestra **Layouts** desde **View**.
2. Selecciona un layout o utiliza **Add** para crear uno. **Rename** y **Delete** gestionan las páginas; no se puede eliminar el último layout.
3. Utiliza el menú contextual del layout para elegir la orientación.
4. Añade elementos desde la barra de Layout:

| Acción | Contenido |
| --- | --- |
| **Add 2D View** | Vista 2D de la escena |
| **Add Legend** | Leyenda de luminarias |
| **Add Event Table** | Información del evento |
| **Add Text** | Notas y títulos |
| **Add Image** | Imágenes, como logotipos |

Edita los ajustes disponibles de cada elemento para elegir contenido y presentación. Comprueba los datos en las [vistas y tablas](views.md) antes de generar documentación.

## Organizar y editar

Selecciona un marco con un clic. **Ctrl + clic** alterna su selección y
**Mayús + clic** añade un elemento. **Mayús + arrastrar** sobre espacio vacío
selecciona los marcos que intersectan el rectángulo, de atrás hacia delante.
En caso de empate se usa el orden Vista 2D, Leyenda, Tabla de eventos, Texto,
Imagen y después el orden almacenado. El clic elige el elemento situado delante.
La selección más reciente es la principal (contorno más oscuro). Al quitar y
volver a seleccionar un elemento, pasa a ser el más reciente. La selección es
independiente de la escena y se borra al cambiar de página.

Arrastra un marco seleccionado para mover toda la selección sin cambiar tamaños
ni posiciones relativas. Solo una selección individual muestra controles de
redimensionado. Haz doble clic en un marco para editar únicamente ese elemento.
**Supr** elimina toda la selección en un paso de Deshacer. El menú contextual de
una selección múltiple ofrece eliminación conjunta. Un clic en espacio vacío
borra la selección; arrastrar sin modificadores desplaza la página. La rueda
cambia el zoom y **Z** ajusta la página.

La barra compartida **Alineación** admite selecciones mixtas de dos o más elementos.
Elige Extensión, Primero seleccionado o Último seleccionado y una de las seis
operaciones de bordes o centrado. Primero y Último siguen el orden de selección
y mantienen inmóvil el marco de referencia. Los límites geométricos usan el
marco completo; los puntos de inserción son las esquinas superiores izquierdas
de los marcos en la página, no las de los aparatos dentro de una vista. Los
controles del plano de trabajo están desactivados en el modo Layout.

Las vistas conservan precisión fraccionaria. Los demás elementos redondean sus
posiciones al punto más cercano, con empates de medio punto hacia el infinito positivo
y un error máximo de 0,5 pt por eje. El arrastre mixto redondea el desplazamiento
común a puntos enteros para conservar las posiciones relativas. La alineación
por extensión de selecciones con marcos enteros se considera resuelta dentro de
0,5 pt, evitando deriva al repetirla. Las escalas, cámaras,
filtros y posiciones de la escena se conservan. Los contornos de selección no se imprimen.

Guarda el proyecto `.pstg` para conservar los layouts. **Export template** crea un paquete portátil `.pslayout` con las imágenes referenciadas. **Import template** acepta `.pslayout` y plantillas antiguas `.json`.

## Exportar PDF

Selecciona un layout con contenido y elige **File → Print Layout...**. Elige un destino `.pdf` con permisos de escritura. El PDF utiliza el tamaño y la orientación del layout seleccionado e incluye sus elementos compatibles. Revisa el archivo antes de imprimir o compartir.

Si faltan vistas, el resultado es incorrecto o falla la exportación, consulta [Resolución de problemas](troubleshooting.md#problemas-con-layouts-y-pdf).

## Tipografía del documento

Usa **Familia tipográfica** en las etiquetas, las leyendas, las tablas de eventos y el texto. Las fuentes de tu equipo se marcan como instaladas. **Actualizar fuentes** vuelve a detectar cambios. El proyecto conserva la selección al abrirse en otro equipo y utiliza una fuente de sustitución si hace falta. El PDF incrusta las fuentes TrueType compatibles cuando sus permisos lo permiten e informa de las sustituciones.

Si falta una fuente, Perastage conserva la elección guardada, usa una fuente de sustitución aprobada y muestra el aviso en los detalles de exportación. Vuelve a abrir el proyecto después de restaurar la fuente.

## Escala física y propiedades de la vista

Haz doble clic en una vista 2D y abre **Propiedades de la vista**. **Libre / Variable** sigue siendo el modo predeterminado para vistas nuevas y archivos antiguos: permite encuadrar con zoom, desplazamiento y ajuste visual. La escala efectiva aproximada es informativa. El control **Encuadre visual** modifica el encuadre visual, no una escala física.

Activa **Fija** para elegir 1:25, 1:50, 1:100, 1:200 o 1:500, o un denominador entre 0,01 y 10000000. Un metro ocupa 20 mm a 1:50 y 10 mm a 1:100. El centro usa metros y los ejes superior X/Y, frontal X/Z o lateral Y/Z; en lateral, la dirección horizontal de pantalla es −Y. Introduce el centro o desplaza directamente la vista en el editor. En modo fijo, el marco rojo muestra el recorte real a la escala elegida. El zoom, el ajuste automático y el control de encuadre quedan bloqueados; arrastrar o usar las flechas cambia el centro sin alterar la escala. Al volver a libre se recupera el zoom anterior y se mantiene el último centro.

Al cambiar de modo se conserva el centro actual en ambos sentidos. Si desplazas el encuadre o editas el centro en modo fijo, ese centro se mantiene al quitar la escala fija y recuperar el zoom libre anterior. Ambos modos usan el visor 2D habitual para la previsualización del Layout, manteniendo el mismo dibujo de la escena y los símbolos.

Los milímetros se muestran sin decimales. Se pueden introducir fracciones y los campos sin modificar conservan toda su precisión interna.

Las flechas ajustan el tamaño del marco en pasos de 1 mm, el centro en pasos de 0,01 m y el denominador de escala de uno en uno, conservando las fracciones internas. También puedes escribir valores personalizados o elegir una escala común. En modo fijo, un aviso visible muestra la escala y explica que el zoom está bloqueado.

Los cambios válidos en **Propiedades de la vista** se previsualizan inmediatamente en el editor, incluidos el modo, la escala, el centro y el tamaño del marco. Mientras se escribe un número incompleto o no válido, se mantiene la última previsualización válida. **Cancel** o cerrar el diálogo restaura las propiedades y el encuadre anteriores; **OK** conserva los cambios en el borrador del editor.

El ancho y alto del marco usan milímetros y conservan la precisión fraccionaria. Para cambiar la posición, mueve el elemento en la página del layout; X/Y no aparecen en este diálogo. Se admiten posiciones parcialmente fuera de página. El tamaño mínimo es 1 punto (0,353 mm) y el límite es 200000 puntos. Mover o redimensionar una vista fija conserva centro y escala, cambiando el área visible. El zoom del layout y los DPI solo afectan a la visualización. Volver a libre conserva el zoom anterior, el último centro, los filtros y la presentación. **Cancel** descarta el borrador; **OK** confirma una operación con Deshacer/Rehacer y persistencia PSTG/PSLAYOUT.

El menú contextual de la página permite A3/A4 y orientación sin escalar elementos. Las páginas con vistas fijas requieren PDF al 100 % y el mismo papel del layout; otro tamaño se rechaza con una explicación. Para usar otro papel, cambia primero el papel del layout. Las páginas libres conservan el ajuste uniforme de salida. Imprime el PDF a tamaño real/100 %: Perastage no controla el escalado del controlador. La escala física garantiza geometría, sin ampliar las garantías de tipografía o estilos existentes.

## Estilos reutilizables de etiquetas de aparatos

Haga clic derecho en un marco de vista 2D y elija **Ajustes de etiquetas de aparatos...**.
Puede heredar la presentación del proyecto, elegir un estilo con nombre, crearlo
con los ajustes actuales, editarlo, renombrarlo o duplicarlo. Los cambios de un
estilo se reflejan en todas las vistas que lo utilizan, incluso en otras páginas.
Un estilo utilizado no se puede eliminar: restaure primero la herencia en sus vistas.

**Personalizar la vista actual...** abre el editor existente con los ámbitos de
vista actual y aparatos seleccionados en esa vista. Seleccione los aparatos en
la escena antes de abrirlo. Se conservan la vista previa, su fondo y el arrastre.
Cada campo editado de cada orientación guarda sus propiedades completas;
los campos no editados heredan. La prioridad es: aparato local, campo de vista,
campo de estilo, aparato de proyecto, valores del proyecto y configuración heredada.
Restablecer el ámbito local no elimina los ajustes del proyecto. Restaurar los
ajustes heredados en el diálogo de vista también elimina la asignación de estilo.

En el editor anidado, Aplicar conserva el borrador y Aceptar lo pasa al diálogo
exterior. Solo Aceptar en el diálogo exterior publica un paso de Deshacer;
Cancelar descarta los cambios. Seleccionar estilos o fondos no modifica el proyecto.
PSTG conserva estilos y ajustes locales; PSLAYOUT incluye los estilos necesarios
y reasigna de forma determinista los identificadores en conflicto al importar.
Las referencias ausentes rechazan la operación con diagnóstico. MVR y GDTF no cambian.
Los tamaños y desplazamientos siguen en metros de escena: no son tamaños constantes
en papel a distintas escalas. Bottom conserva la clave de estilo Side y la proyección
Top por compatibilidad; no añade una orientación SVG estándar de GDTF.

En el **2D View Editor**, haga clic en una luminaria para seleccionar sus etiquetas; Mayús-clic añade o quita luminarias. **Edit Fixture Labels...** abre el ámbito local seleccionado. Arrastrar sigue desplazando la cámara y no mueve luminarias. La selección del proyecto y su historial no cambian. El contorno y el relleno de las etiquetas en pantalla usan la misma rasterización y redondeo de píxeles, con el grosor tradicional de la escena, también con escalado de pantalla. El PDF conserva sus medidas en metros de escena.

Todas las etiquetas de luminarias 2D, incluidas las heredadas sin editar, usan ahora los mismos archivos Noto Sans, posiciones de letras y líneas en el visor, editor y PDF. Los ajustes numéricos guardados no se reescriben ni generan historial al abrir el editor. Las etiquetas que usaban una fuente del sistema pueden cambiar de aspecto para coincidir con el editor y la exportación. La vista previa se ajusta a su marco: la ampliación en píxeles puede variar, pero no las proporciones ni el espaciado. Las medidas continúan en metros de escena. Las capturas antiguas de Layout se regeneran automáticamente.

## Etiquetas y barras de escala

Selecciona una vista 2D y elige **Añadir etiqueta de escala** o **Añadir barra
de escala** en la barra de Layout. Si no has seleccionado una vista compatible,
se usa la única compatible de la página o se te pide elegir. En **Propiedades →
Anotación de escala**, selecciona **Etiqueta y barra de escala** para mostrar las dos.
Se admiten vistas ortográficas de escala fija y libre.

La escala fija usa su denominador. La libre se calcula con los metros de la
escena y el tamaño del marco en el papel. El zoom del contenido y el encuadre
pueden cambiarla. El desplazamiento, la ampliación de la hoja y el DPI la
mantienen. La etiqueta muestra hasta dos decimales en las escalas habituales.
La barra se calcula sin redondear.

En Propiedades puedes cambiar la vista asociada, la distancia, las divisiones,
la fuente, los colores, el fondo y la altura de la barra. Al cambiar la escala de la vista, la barra conserva su ancho en papel y actualiza las graduaciones. Cambia la **distancia representada** para ajustar el ancho a la escala actual. Puedes moverla con **Transformar** o alinearla
con la barra de **Alineación**. Las unidades del proyecto, los metros y los pies
cambian la presentación de los valores y conservan la distancia representada.

Si la vista falta o su escala no se puede resolver, la hoja muestra **N/A** y
Propiedades explica el motivo. Elige otra vista o restaura la anterior. Las
vistas en perspectiva no tienen una única escala. El proyecto conserva la
anotación. El PDF omite las anotaciones sin resolver e informa del motivo.

Exporta al tamaño de la página e imprime a tamaño real (100 %), con el ajuste
de página desactivado en el lector PDF y la impresora. Las anotaciones se guardan
en los archivos PSTG y las plantillas de Layout de Perastage, fuera de la escena MVR estándar.

Al abrir un PSTG, Layouts recupera las imágenes válidas y vuelve a generar las
obsoletas o ausentes. Las leyendas dan prioridad a los símbolos del proyecto y
pueden componer dibujos GDTF compatibles o proyectar la geometría completa.
La orientación de la leyenda se define respecto a la luminaria.

### Cotas en una vista

Activa **Mostrar cotas** en las propiedades de cada vista. La vista superior muestra XY, la frontal XZ y la lateral YZ. La escala cambia el tamaño en papel y conserva el valor medido. Las cotas visibles se incluyen en el PDF vectorial. Las plantillas conservan el ajuste de visibilidad.

## Filtros de contenido y leyendas dinámicas

Selecciona una vista 2D y abre **Filtros de contenido** desde Propiedades o el editor 2D. Las entradas marcadas se incluyen. Puedes buscar, incluir o excluir todas las entradas de una categoría y restablecer los filtros. Confirma el editor para guardar el borrador. Basta con excluir una capa, clase, grupo, posición de montaje, tipo de luminaria o categoría para ocultar sus elementos. Los grupos incluyen sus descendientes. Los elementos bloqueados pueden verse. Las cotas dependen de su visibilidad, capa y categoría.

Al editar una leyenda elige **Proyecto completo** (valor anterior), **Vista vinculada** o **Filtros personalizados**. Si seleccionas una sola vista al crear la leyenda, queda vinculada. El recuento incluye las luminarias que pasan los filtros aunque queden fuera del encuadre. Los filtros personalizados solo afectan a esa leyenda. Se incluyen los elementos nuevos salvo exclusión. Un resultado vacío se mantiene vacío. Si falta la vista, elige otro origen. Las referencias ausentes se ignoran y se conservan hasta que las marques o restablezcas los filtros.

Puedes mostrar cantidad, fabricante, modo DMX y total. Un guion indica valores mixtos o canales por luminaria desconocidos. El total suma las filas habilitadas, incluso las recortadas. El tamaño del texto y la altura de fila se expresan en puntos. Cero activa el ajuste automático. PSTG y las plantillas conservan los ajustes. El PDF usa el contenido de la vista previa y el MVR conserva toda la escena.

Selecciona una vista y su leyenda y elige **Duplicar** para vincular las copias. Si duplicas solo la leyenda, conserva su vínculo.
