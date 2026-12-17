/*
NovaFX Zonas TikTok
Copyright (C) 2026 NovaFX Pack contributors
SPDX-License-Identifier: GPL-2.0-or-later
*/

/* Cálculo de las zonas. No depende de OBS, así se puede probar solo (tests/test-zonas.c). */

#include "zonas-tiktok.h"

static float clamp01(float v)
{
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

size_t zonas_tiktok_calcular(const struct zonas_config *cfg, float ancho, float alto, struct zona_rect *out,
			     size_t max_out, struct zona_rect *libre)
{
	size_t n = 0;
	float arriba = cfg->zona_arriba ? clamp01(cfg->arriba_alto) * alto : 0.0f;
	float com_alto = cfg->zona_comentarios ? clamp01(cfg->comentarios_alto) * alto : 0.0f;
	float com_ancho = clamp01(cfg->comentarios_ancho) * ancho;
	float bot_ancho = cfg->zona_botones ? clamp01(cfg->botones_ancho) * ancho : 0.0f;
	float bot_desde = clamp01(cfg->botones_desde) * alto;

	/* Los botones nunca empiezan dentro de la franja de arriba. */
	if (bot_desde < arriba)
		bot_desde = arriba;

	if (arriba > 0.0f && n < max_out)
		out[n++] = (struct zona_rect){0.0f, 0.0f, ancho, arriba};

	if (com_alto > 0.0f && com_ancho > 0.0f && n < max_out)
		out[n++] = (struct zona_rect){0.0f, alto - com_alto, com_ancho, com_alto};

	if (bot_ancho > 0.0f && bot_desde < alto && n < max_out)
		out[n++] = (struct zona_rect){ancho - bot_ancho, bot_desde, bot_ancho, alto - bot_desde};

	if (libre) {
		/* Zona libre: el rectángulo más grande que no toca ninguna zona tapada. */
		float x0 = 0.0f;
		float y0 = arriba;
		float x1 = ancho - bot_ancho;
		float y1 = alto - com_alto;
		if (bot_ancho > 0.0f && bot_desde < y1 && bot_desde > y0) {
			/* Los botones bajan hasta abajo: el rectángulo libre puede ser ancho hasta
			 * donde empiezan, o angosto hasta donde empiezan los comentarios.
			 * Elegimos el de mayor área. */
			float area_ancho = (ancho - x0) * (bot_desde - y0);
			float area_angosto = (x1 - x0) * (y1 - y0);
			if (area_ancho > area_angosto) {
				x1 = ancho;
				y1 = bot_desde;
			}
		}
		if (x1 < x0)
			x1 = x0;
		if (y1 < y0)
			y1 = y0;
		*libre = (struct zona_rect){x0, y0, x1 - x0, y1 - y0};
	}
	return n;
}

/* ------------------------------------------------------------------------------------------ */
/* Plantillas de dispositivos                                                                 */
/* ------------------------------------------------------------------------------------------ */

/* Interfaz de TikTok LIVE en fracción de la pantalla. Aproximada: se calibra con una captura. */
#define UI_TELEFONO {true, true, true, 0.13f, 0.30f, 0.75f, 0.15f, 0.52f}
#define UI_TELEFONO_SIN_NOTCH {true, true, true, 0.10f, 0.32f, 0.75f, 0.16f, 0.50f}
#define UI_TABLET {true, true, true, 0.08f, 0.26f, 0.50f, 0.08f, 0.55f}

static const struct zonas_dispositivo dispositivos[] = {
	{"android-20-9", "Disp.Android209", 1080.0f, 2400.0f, UI_TELEFONO},
	{"android-19-5-9", "Disp.Android1959", 1080.0f, 2340.0f, UI_TELEFONO},
	{"iphone-12", "Disp.iPhone12", 1170.0f, 2532.0f, UI_TELEFONO},
	{"iphone-14pro", "Disp.iPhone14Pro", 1179.0f, 2556.0f, UI_TELEFONO},
	{"iphone-17", "Disp.iPhone17", 1206.0f, 2622.0f, UI_TELEFONO},
	{"iphone-promax", "Disp.iPhoneProMax", 1290.0f, 2796.0f, UI_TELEFONO},
	{"iphone-se", "Disp.iPhoneSE", 750.0f, 1334.0f, UI_TELEFONO_SIN_NOTCH},
	{"ipad", "Disp.iPad", 1640.0f, 2360.0f, UI_TABLET},
	{"tablet-android", "Disp.TabletAndroid", 1600.0f, 2560.0f, UI_TABLET},
};

size_t zonas_dispositivos_cantidad(void)
{
	return sizeof(dispositivos) / sizeof(dispositivos[0]);
}

const struct zonas_dispositivo *zonas_dispositivo(size_t indice)
{
	return indice < zonas_dispositivos_cantidad() ? &dispositivos[indice] : NULL;
}

const struct zonas_dispositivo *zonas_dispositivo_por_id(const char *id)
{
	if (!id)
		return NULL;
	for (size_t i = 0; i < zonas_dispositivos_cantidad(); i++) {
		const char *a = dispositivos[i].id;
		const char *b = id;
		while (*a && *a == *b) {
			a++;
			b++;
		}
		if (*a == '\0' && *b == '\0')
			return &dispositivos[i];
	}
	return NULL;
}

/* Pasa un rectángulo de la pantalla (fracciones) al lienzo (píxeles) y lo recorta a lo visible. */
static bool pantalla_a_lienzo(struct zona_rect r, float vx0, float vw, float ancho, float alto, struct zona_rect *dst)
{
	float x0 = (r.x - vx0) / vw * ancho;
	float x1 = (r.x + r.w - vx0) / vw * ancho;
	if (x0 < 0.0f)
		x0 = 0.0f;
	if (x1 > ancho)
		x1 = ancho;
	float y0 = r.y * alto;
	float y1 = (r.y + r.h) * alto;
	if (x1 <= x0 || y1 <= y0)
		return false;
	*dst = (struct zona_rect){x0, y0, x1 - x0, y1 - y0};
	return true;
}

size_t zonas_dispositivo_calcular(const struct zonas_dispositivo *d, float ancho, float alto, struct zona_rect *out,
				  size_t max_out, struct zona_rect *recortes, size_t *n_recortes,
				  struct zona_rect *libre)
{
	if (n_recortes)
		*n_recortes = 0;
	if (!d || ancho <= 0.0f || alto <= 0.0f || d->pantalla_ancho <= 0.0f || d->pantalla_alto <= 0.0f)
		return 0;

	/* El video llena el alto de la pantalla. vw = ancho del video en anchos de pantalla. */
	const float aspecto_lienzo = ancho / alto;
	const float aspecto_pantalla = d->pantalla_ancho / d->pantalla_alto;
	const float vw = aspecto_lienzo / aspecto_pantalla;
	const float vx0 = (1.0f - vw) * 0.5f;

	/* Zonas en coordenadas de pantalla (pantalla de 1 x 1). */
	struct zona_rect en_pantalla[3];
	struct zona_rect libre_pantalla;
	size_t n = zonas_tiktok_calcular(&d->ui, 1.0f, 1.0f, en_pantalla, 3, &libre_pantalla);

	size_t escritas = 0;
	for (size_t i = 0; i < n && escritas < max_out; i++) {
		if (pantalla_a_lienzo(en_pantalla[i], vx0, vw, ancho, alto, &out[escritas]))
			escritas++;
	}

	/* Pantalla más angosta que el lienzo: los costados no se ven (ignoramos cortes de menos de 2 px). */
	const float corte = vw > 1.0f ? ancho * (vw - 1.0f) / (2.0f * vw) : 0.0f;
	if (recortes && n_recortes && corte >= 2.0f) {
		recortes[0] = (struct zona_rect){0.0f, 0.0f, corte, alto};
		recortes[1] = (struct zona_rect){ancho - corte, 0.0f, corte, alto};
		*n_recortes = 2;
	}

	if (libre) {
		if (!pantalla_a_lienzo(libre_pantalla, vx0, vw, ancho, alto, libre))
			*libre = (struct zona_rect){0.0f, 0.0f, 0.0f, 0.0f};
	}
	return escritas;
}
