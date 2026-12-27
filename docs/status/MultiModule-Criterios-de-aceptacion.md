# PBx Guitar — Multi Module
## Criterios funcionales de aceptación

Estos criterios documentan cómo debería sentirse la variante terminada. No constituyen una implementación, un procedimiento de modificación de firmware ni una invitación a realizar nuevas pruebas ahora.

| Área | Resultado esperado |
|---|---|
| Editor de cadena | Añadir, seleccionar, editar y eliminar módulos desde la interfaz habitual, sin combos ocultos ni depender de un preset de demostración. |
| Instancias repetidas | Poder elegir dos efectos de una misma categoría, por ejemplo compresor y pitch, si los recursos lo permiten. La capacidad no se limita a PRE. |
| Independencia | Cada instancia tiene sus propios parámetros y estado de encendido; apagar el pitch no debe apagar el compresor. |
| Orden de señal | La cadena presenta los módulos en el orden efectivo y permite organizarlos cuando el diseño lo admita. |
| Recursos | Informar de forma clara cuando una combinación no es viable; no eliminar ni sustituir silenciosamente otros efectos. |
| Escenas | BASE, SC1 y SC2 conservan su función; los ajustes y estados permitidos deben quedar asociados correctamente a la escena. |
| Presets | El guardado, recarga y cambio de preset mantienen la configuración compatible; comunicar cualquier limitación con versiones anteriores. |
| Control físico | Los footswitches y la navegación de PBx Base mantienen su comportamiento previsto. |
| Compatibilidad | Conservar los módulos originales y el looper; Multi Module no implica NAM2 ni retirar funciones de Base. |
| Estabilidad | Sonido estable, controles coherentes y sin silencios, errores o cambios involuntarios al modificar la cadena. |
| Entrega | Una variante diferenciada, con interfaz completa y documentación de límites reales; no declarar versión lista por una sola prueba. |

## Evidencia mínima para considerar concluida la variante
- Separar pruebas simuladas de una validación en la GP-50 real.
- Distinguir funciones disponibles, restricciones y cuestiones sin comprobar.
- Verificar el flujo de usuario completo, no solo dos efectos fijados de antemano.
- Mantener la versión Base independiente y el proyecto experimental en pausa hasta nueva decisión.

**Estado de aceptación:** pendiente. Ningún BIN integral está validado en hardware al 27/12/2026.
