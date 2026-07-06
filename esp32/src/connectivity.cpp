// ============================================================================
//  connectivity.cpp -- MIGRADO a http_task.cpp (FreeRTOS task en core 0)
// ============================================================================
//  Todo el HTTP se maneja ahora en http_task.cpp que corre en core 0 del ESP32.
//  Esto evita que las llamadas HTTP bloqueen el loop principal (LCD + sensores).
//
//  Este archivo se conserva vacio solo para evitar errores de build si alguna
//  referencia antigua lo busca. Se puede eliminar en una limpieza futura.
// ============================================================================

// (vacio intencionalmente)
