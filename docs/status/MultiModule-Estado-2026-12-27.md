# PBx Guitar — Multi Module (Motor3)
## Estado al 27 de diciembre de 2026

**Estado: pausado.** Este documento conserva resultados ya registrados. No se reanudó el desarrollo, modificó firmware, compiló ni instaló una nueva versión. PBx Base-V5 permanece independiente e intacta.

### Objetivo funcional
Permitir añadir instancias independientes a la cadena de efectos de la Valeton GP-50, desde la interfaz de la propia pedalera. Por ejemplo, conservar un compresor y añadir un pitch en PRE, modificar sus parámetros y encender/apagar cada efecto por separado. La idea no se limita a PRE: se quiere poder repetir categorías de efectos según compatibilidad y recursos. No se pretende reemplazar otro módulo original ni sacrificar el looper en esta variante.

### Qué se comprobó en la pedalera
- Una prueba fija permitió escuchar pitch y compresión conjuntamente. El probador confirmó con audífonos que la compresión cambiaba al probar con y sin pitch.
- El preset de prueba 99 funcionó en una iteración anterior, aunque el probador observó que el menú se veía extraño.
- Las pruebas posteriores no siempre mostraron las opciones esperadas; en particular, el supuesto Twin Comp no apareció en el menú del dispositivo. No se considera una función disponible ni parte del firmware original.
- El usuario rechazó las combinaciones fijas y los gestos especiales de activación como producto final. La prueba de dos efectos juntos no acredita una cadena dinámica completa.

### Qué se reportó en simulación, no validado físicamente
- Se investigó la selección dinámica de módulos adicionales (PRE, MOD y DLY), con parámetros y estados independientes. Las pruebas mostraron que la admisión depende del perfil de recursos de cada combinación; no todas caben simultáneamente.
- Se avanzó en un editor dinámico y en la conservación de efectos adicionales al guardar escenas BASE, SC1 y SC2 en casos simulados, sin alterar los delays originales de las escenas.
- Se reportó que volver a guardar con PBx Base elimina la información exclusiva de la variante experimental; esto debe considerarse una limitación de compatibilidad, no una garantía en hardware.

### Pendientes y límites
- El último trabajo nocturno quedó interrumpido antes de verificar la corrección de estados de escena incompatibles y completar la validación integral. No existe un BIN integral aprobado para instalar.
- Falta comprobar físicamente la experiencia completa del editor, la independencia de instancias y ajustes, guardado, recuperación de configuración y estabilidad con distintos presets.
- Recursos: las mediciones de laboratorio y las estimaciones no equivalen a capacidad garantizada en la pedalera. No se debe prometer un número ilimitado de módulos ni un porcentaje fijo de capacidad libre.
- El enfoque de Multi Module es distinto de NAM2; no se deben mezclar sus resultados ni afirmar que uno valida al otro.
- No publicar binarios ni componentes propietarios. La versión Base publicada es la referencia estable: https://github.com/psbarrales/PBx-Guitar.

### Decisión
Mantener en pausa el proyecto experimental. Conservar el logro comprobado (dos efectos coexistentes en una prueba concreta), las limitaciones y el objetivo de usuario. No ofrecer otra prueba aislada como si fuera una versión terminada.
