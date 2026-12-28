# Abrir archivos MVR

Al importar MVR, **Detalles** muestra los avisos agrupados por código. Puedes seguir trabajando si son recuperables. Un error fatal detiene la importación y conserva la escena anterior. Las capas con nombres repetidos se distinguen por su UUID.

Si falta un perfil, se puede guardar un cubo provisional con la referencia, el modo y las direcciones originales. Se desconoce su ocupación DMX. Revisa los modos pendientes en la cola de descargas antes de usar el patch.

## Abrir o importar

Utiliza **File → Import MVR...** y elige:

- **Open as new project** para sustituir la escena tras las comprobaciones habituales de cambios sin guardar.
- **Merge into current project** para añadir contenido conservando tu trabajo.

Abrir un `.mvr` directamente al iniciar o mediante una asociación de archivos compatible del sistema operativo lo abre como proyecto nuevo. Cancelar la elección de importación conserva el proyecto actual.

Revisa la escena importada en [2D/3D](views.md) y en las tablas Fixtures, Trusses, Supports y Objects. Utiliza [Inspector](inspector.md) para examinar un paquete sin importarlo.

## Arrastrar y soltar en un visor de escena

Arrastra archivos desde el gestor de archivos al **visor 2D** o al **visor 3D**.

- **3DS / GLB / OBJ** Suelta varios modelos juntos, sin mezclarlos con otros archivos. Confirma cada colocación en el visor de destino. El proyecto copia los recursos locales y convierte OBJ a GLB. Mantén las dependencias dentro de la carpeta del modelo.
- **TXT / PDF** Suelta un solo archivo para revisarlo y editarlo en Crear desde texto. Solo Aplicar crea objetos. Los PDF escaneados necesitan una capa de texto.
- **GDTF** abre **Añadir aparato** con la colocación continua activada. Confirma los ajustes y haz clic en el visor que recibió el archivo para colocar cada aparato. Pulsa Esc o haz clic derecho para terminar y retirar la vista previa sin colocar. Desactiva la colocación continua para usar una cantidad fija. El proyecto guarda su propia copia de la definición.
- **MVR** permite abrir como proyecto nuevo o fusionar con el proyecto actual. Los objetos importados mantienen sus coordenadas.
- **PSTG** abre el proyecto y pide guardar cuando hay cambios pendientes.

Suelta un solo archivo de proyecto o varios GDTF. Después de cada GDTF puedes continuar con el siguiente o cancelar el resto. Los aparatos ya colocados se mantienen. Termina cualquier colocación activa antes de volver a soltar archivos.
Las propiedades muestran la geometría de las cotas y las distancias medidas al milímetro más próximo. Los pies decimales son aproximados. Selecciona una sola pantalla de vídeo editable para cambiar su anchura, altura o fondo en Geometría sin moverla.

## Conflictos al fusionar

Si coinciden UUIDs, puedes generar UUIDs nuevos para los objetos entrantes (opción predeterminada, que conserva ambas escenas), sustituir los objetos coincidentes del proyecto u omitir los objetos entrantes en conflicto.

Si un nombre de tipo de luminaria corresponde a otra definición GDTF o modo, elige la definición del proyecto, conserva la importada con otro nombre de tipo o cancela la fusión. Una fusión cancelada o fallida restaura el proyecto actual.

Las direcciones DMX duplicadas generan avisos en Console que no bloquean la operación. Revisa y corrige el patch después de fusionar.

## Recursos y almacenamiento del proyecto

Los GDTF, símbolos y modelos importados se conservan entre los recursos del proyecto para poder localizarlos al guardar y volver a abrir. Comprueba los perfiles y modos que falten antes de exportar; consulta [Descargar GDTF](gdtf-download.md) y [Resolución de problemas](troubleshooting.md).

Guarda el trabajo en `.pstg`, que conserva el contexto de Perastage, los layouts y los símbolos del proyecto. MVR es el formato de intercambio. Perastage guarda sus metadatos de intercambio en UserData propio compatible con el estándar; otras aplicaciones pueden no conservarlos.

Los valores importados de FixtureID, FixtureIDNumeric y UnitNumber se conservan en los fixtures, trusses, soportes y objetos de escena compatibles, incluidos los ceros, duplicados y la presencia opcional de UnitNumber. Copiar y fusionar no renumera esas etiquetas de forma implícita. Los valores que exceden el rango de enteros admitido bloquean el guardado y la exportación; conserva el archivo original. Sigue siendo posible editar la numeración de forma explícita.

## Exportar MVR

1. Elige **File → Export MVR...**.
2. Elige el destino; si existe un nombre de proyecto, se utiliza para sugerir el nombre de archivo.
3. Exporta y comprueba el resultado en la aplicación de destino.

[Preferencias](preferences.md#importación--exportación-mvr) ofrece una opción de compatibilidad para la geometría de trusses. Los símbolos del proyecto guardados en PSTG no se exportan a MVR ni a los GDTF incrustados.

La exportación normal siempre usa MVR canónico y coincide con `scene.mvr` de PSTG para el mismo estado de escena. Para crear un archivo alternativo, activa **Usar la exportación de compatibilidad para este archivo** en el diálogo de exportación y elige la representación. La preferencia guardada sugiere esa elección; no activa la compatibilidad automáticamente. Geometry3D directo expande las referencias Symbol/Symdef de los trusses sin modificar la escena del proyecto ni sus identificadores.


## Recuperación de proyectos

Si falla el guardado normal, Perastage intenta guardar el trabajo actual en
un archivo `.recovery.pstg` separado y muestra la ruta completa. El proyecto
anterior queda intacto y la sesión sigue sin guardar. Abre el archivo con
**Archivo → Abrir** y usa **Guardar como** para crear un proyecto normal cuando
resuelvas el problema indicado. Si faltaba un recurso, localiza el archivo
original y restablece su vínculo.

Si el guardado normal indica que se ha reparado la escena, vuelve a abrir el
proyecto guardado para seguir editando la escena reparada. El registro de
diagnóstico detalla las correcciones.

Tras importar puedes trabajar en la escena con el resumen de avisos abierto. Pulsa **Detalles** para ver los mensajes de cada grupo. Los fallos graves detienen la operación y conservan la escena anterior.
