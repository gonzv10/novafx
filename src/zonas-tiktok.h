/*
NovaFX Zonas TikTok
Copyright (C) 2026 NovaFX Pack contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Rectángulo en píxeles del lienzo. */
struct zona_rect {
	float x, y, w, h;
};

/* Configuración de las zonas, con medidas en fracción del lienzo (0..1). */
struct zonas_config {
	bool zona_arriba;
	bool zona_comentarios;
	bool zona_botones;
	float arriba_alto;
	float comentarios_alto;
	float comentarios_ancho;
	float botones_ancho;
	float botones_desde;
};

/*
 * Calcula los rectángulos tapados por TikTok (hasta max_out) y, si libre != NULL,
 * el rectángulo libre más grande. Devuelve cuántos rectángulos tapados escribió.
 */
size_t zonas_tiktok_calcular(const struct zonas_config *cfg, float ancho, float alto, struct zona_rect *out,
			     size_t max_out, struct zona_rect *libre);

/* ---- Plantillas de dispositivos ---------------------------------------------------------- */

/* Un dispositivo: tamaño de su pantalla (vertical) y dónde pone TikTok su interfaz, en fracción
 * de la PANTALLA (no del lienzo). Las medidas de la interfaz son aproximadas. */
struct zonas_dispositivo {
	const char *id;    /* clave estable para guardar en la configuración */
	const char *texto; /* clave de traducción en data/locale */
	float pantalla_ancho;
	float pantalla_alto;
	struct zonas_config ui;
};

size_t zonas_dispositivos_cantidad(void);
const struct zonas_dispositivo *zonas_dispositivo(size_t indice);
/* Busca por id; NULL si no existe (o si es "personalizado"). */
const struct zonas_dispositivo *zonas_dispositivo_por_id(const char *id);

/*
 * Calcula las zonas para un dispositivo sobre un lienzo de ancho x alto.
 * TikTok llena el alto de la pantalla con el video: en pantallas más angostas que el lienzo
 * se recortan los costados (recortes), y en pantallas más anchas sobra espacio a los lados.
 * - out: zonas tapadas por la interfaz, ya pasadas a píxeles del lienzo (hasta max_out).
 * - recortes: partes del lienzo que no se ven en ese dispositivo (hasta 2). *n_recortes = cuántas.
 * - libre: zona libre, en píxeles del lienzo.
 * Devuelve cuántas zonas tapadas escribió en out.
 */
size_t zonas_dispositivo_calcular(const struct zonas_dispositivo *d, float ancho, float alto, struct zona_rect *out,
				  size_t max_out, struct zona_rect *recortes, size_t *n_recortes,
				  struct zona_rect *libre);

#ifdef __cplusplus
}
#endif
