/*
NovaFX Zonas TikTok
Copyright (C) 2026 NovaFX Pack contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

/*
 * Fuente "Zonas seguras de TikTok".
 *
 * Dibuja sobre todo el lienzo las zonas que la interfaz de TikTok LIVE tapa
 * (arriba: nombre y espectadores; abajo: comentarios; derecha: botones y regalos)
 * y, opcionalmente, un marco verde alrededor de la zona libre.
 *
 * Es una guía para armar la escena: por defecto deja de dibujarse mientras
 * transmites, grabas o usas la cámara virtual, así nunca sale en el directo.
 */

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <graphics/vec4.h>
#include <plugin-support.h>

#include "zonas-tiktok.h"

/* Medidas por defecto, en % del lienzo. Son aproximadas: se calibran con una captura de un live. */
#define DEF_ARRIBA_ALTO 12
#define DEF_COMENTARIOS_ALTO 30
#define DEF_COMENTARIOS_ANCHO 80
#define DEF_BOTONES_ANCHO 16
#define DEF_BOTONES_DESDE 45
#define DEF_OPACIDAD 40
#define DEF_COLOR 0xFF3B30FF /* ABGR: rojo #FF3B30 opaco */
#define COLOR_LIBRE 0xFF59C734 /* ABGR: verde #34C759 opaco */
#define COLOR_RECORTE 0xFF1E1E1E /* ABGR: casi negro, para lo que el celular recorta */
#define DEF_PLANTILLA "android-20-9"
#define PERSONALIZADO "personalizado"

struct zonas_tiktok {
	obs_source_t *source;

	bool ocultar_en_vivo;
	bool salida_activa;

	bool zona_arriba;
	bool zona_comentarios;
	bool zona_botones;
	bool mostrar_libre;
	bool mostrar_recortes;
	const struct zonas_dispositivo *dispositivo; /* NULL = medidas personalizadas */

	float arriba_alto;       /* 0..1 */
	float comentarios_alto;  /* 0..1 */
	float comentarios_ancho; /* 0..1 */
	float botones_ancho;     /* 0..1 */
	float botones_desde;     /* 0..1, desde arriba */

	uint32_t color;
	float opacidad; /* 0..1 */
};

/* ---------------------------------------------------------------------------------------- */
/* Fuente de OBS                                                                              */
/* ---------------------------------------------------------------------------------------- */

static const char *zonas_get_name(void *unused)
{
	UNUSED_PARAMETER(unused);
	return obs_module_text("ZonasTikTok");
}

static void zonas_update(void *data, obs_data_t *settings)
{
	struct zonas_tiktok *z = data;
	z->ocultar_en_vivo = obs_data_get_bool(settings, "ocultar_en_vivo");
	z->zona_arriba = obs_data_get_bool(settings, "zona_arriba");
	z->zona_comentarios = obs_data_get_bool(settings, "zona_comentarios");
	z->zona_botones = obs_data_get_bool(settings, "zona_botones");
	z->mostrar_libre = obs_data_get_bool(settings, "mostrar_libre");
	z->mostrar_recortes = obs_data_get_bool(settings, "mostrar_recortes");
	z->dispositivo = zonas_dispositivo_por_id(obs_data_get_string(settings, "plantilla"));
	z->arriba_alto = (float)obs_data_get_int(settings, "arriba_alto") / 100.0f;
	z->comentarios_alto = (float)obs_data_get_int(settings, "comentarios_alto") / 100.0f;
	z->comentarios_ancho = (float)obs_data_get_int(settings, "comentarios_ancho") / 100.0f;
	z->botones_ancho = (float)obs_data_get_int(settings, "botones_ancho") / 100.0f;
	z->botones_desde = (float)obs_data_get_int(settings, "botones_desde") / 100.0f;
	z->color = (uint32_t)obs_data_get_int(settings, "color");
	z->opacidad = (float)obs_data_get_int(settings, "opacidad") / 100.0f;
}

static void *zonas_create(obs_data_t *settings, obs_source_t *source)
{
	struct zonas_tiktok *z = bzalloc(sizeof(*z));
	z->source = source;
	zonas_update(z, settings);
	return z;
}

static void zonas_destroy(void *data)
{
	bfree(data);
}

static void zonas_defaults(obs_data_t *settings)
{
	obs_data_set_default_bool(settings, "ocultar_en_vivo", true);
	obs_data_set_default_bool(settings, "zona_arriba", true);
	obs_data_set_default_bool(settings, "zona_comentarios", true);
	obs_data_set_default_bool(settings, "zona_botones", true);
	obs_data_set_default_bool(settings, "mostrar_libre", true);
	obs_data_set_default_bool(settings, "mostrar_recortes", true);
	obs_data_set_default_string(settings, "plantilla", DEF_PLANTILLA);
	obs_data_set_default_int(settings, "arriba_alto", DEF_ARRIBA_ALTO);
	obs_data_set_default_int(settings, "comentarios_alto", DEF_COMENTARIOS_ALTO);
	obs_data_set_default_int(settings, "comentarios_ancho", DEF_COMENTARIOS_ANCHO);
	obs_data_set_default_int(settings, "botones_ancho", DEF_BOTONES_ANCHO);
	obs_data_set_default_int(settings, "botones_desde", DEF_BOTONES_DESDE);
	obs_data_set_default_int(settings, "color", DEF_COLOR);
	obs_data_set_default_int(settings, "opacidad", DEF_OPACIDAD);
}

static bool restaurar_medidas(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(props);
	UNUSED_PARAMETER(property);
	struct zonas_tiktok *z = data;
	obs_data_t *s = obs_source_get_settings(z->source);
	const char *claves[] = {"arriba_alto",   "comentarios_alto", "comentarios_ancho",
				"botones_ancho", "botones_desde",    "opacidad",
				"color"};
	for (size_t i = 0; i < sizeof(claves) / sizeof(claves[0]); i++)
		obs_data_unset_user_value(s, claves[i]);
	obs_source_update(z->source, s);
	obs_data_release(s);
	return true; /* refresca la ventana de propiedades */
}

static bool plantilla_cambiada(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	const bool personalizado = zonas_dispositivo_por_id(obs_data_get_string(settings, "plantilla")) == NULL;
	const char *grupos[] = {"zona_arriba", "zona_comentarios", "zona_botones", "restaurar"};
	for (size_t i = 0; i < sizeof(grupos) / sizeof(grupos[0]); i++)
		obs_property_set_visible(obs_properties_get(props, grupos[i]), personalizado);
	obs_property_set_visible(obs_properties_get(props, "mostrar_recortes"), !personalizado);
	return true;
}

static obs_properties_t *zonas_properties(void *data)
{
	obs_properties_t *props = obs_properties_create();
	obs_property_t *p;

	p = obs_properties_add_list(props, "plantilla", obs_module_text("Plantilla"), OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_STRING);
	for (size_t i = 0; i < zonas_dispositivos_cantidad(); i++) {
		const struct zonas_dispositivo *d = zonas_dispositivo(i);
		obs_property_list_add_string(p, obs_module_text(d->texto), d->id);
	}
	obs_property_list_add_string(p, obs_module_text("Personalizado"), PERSONALIZADO);
	obs_property_set_long_description(p, obs_module_text("Plantilla.Ayuda"));
	obs_property_set_modified_callback(p, plantilla_cambiada);

	obs_properties_add_bool(props, "mostrar_recortes", obs_module_text("MostrarRecortes"));

	p = obs_properties_add_bool(props, "ocultar_en_vivo", obs_module_text("OcultarEnVivo"));
	obs_property_set_long_description(p, obs_module_text("OcultarEnVivo.Ayuda"));

	obs_properties_t *arriba = obs_properties_create();
	p = obs_properties_add_int_slider(arriba, "arriba_alto", obs_module_text("Alto"), 0, 40, 1);
	obs_property_int_set_suffix(p, " %");
	obs_properties_add_group(props, "zona_arriba", obs_module_text("ZonaArriba"), OBS_GROUP_CHECKABLE, arriba);

	obs_properties_t *com = obs_properties_create();
	p = obs_properties_add_int_slider(com, "comentarios_alto", obs_module_text("Alto"), 0, 60, 1);
	obs_property_int_set_suffix(p, " %");
	p = obs_properties_add_int_slider(com, "comentarios_ancho", obs_module_text("Ancho"), 0, 100, 1);
	obs_property_int_set_suffix(p, " %");
	obs_properties_add_group(props, "zona_comentarios", obs_module_text("ZonaComentarios"), OBS_GROUP_CHECKABLE,
				 com);

	obs_properties_t *bot = obs_properties_create();
	p = obs_properties_add_int_slider(bot, "botones_ancho", obs_module_text("Ancho"), 0, 40, 1);
	obs_property_int_set_suffix(p, " %");
	p = obs_properties_add_int_slider(bot, "botones_desde", obs_module_text("BotonesDesde"), 0, 100, 1);
	obs_property_int_set_suffix(p, " %");
	obs_properties_add_group(props, "zona_botones", obs_module_text("ZonaBotones"), OBS_GROUP_CHECKABLE, bot);

	obs_properties_add_bool(props, "mostrar_libre", obs_module_text("MostrarLibre"));
	obs_properties_add_color_alpha(props, "color", obs_module_text("Color"));
	p = obs_properties_add_int_slider(props, "opacidad", obs_module_text("Opacidad"), 5, 100, 1);
	obs_property_int_set_suffix(p, " %");

	obs_properties_add_button2(props, "restaurar", obs_module_text("Restaurar"), restaurar_medidas, data);
	obs_properties_add_text(props, "nota", obs_module_text("Nota"), OBS_TEXT_INFO);
	return props;
}

static uint32_t zonas_width(void *data)
{
	UNUSED_PARAMETER(data);
	struct obs_video_info ovi;
	return obs_get_video_info(&ovi) ? ovi.base_width : 0;
}

static uint32_t zonas_height(void *data)
{
	UNUSED_PARAMETER(data);
	struct obs_video_info ovi;
	return obs_get_video_info(&ovi) ? ovi.base_height : 0;
}

static void zonas_tick(void *data, float seconds)
{
	UNUSED_PARAMETER(seconds);
	struct zonas_tiktok *z = data;
	/* Sin interfaz de OBS (p. ej. en pruebas) estas funciones devuelven false. */
	z->salida_activa = obs_frontend_streaming_active() || obs_frontend_recording_active() ||
			   obs_frontend_virtualcam_active();
}

static void dibujar_rect(float x, float y, float w, float h)
{
	if (w <= 0.0f || h <= 0.0f)
		return;
	gs_matrix_push();
	gs_matrix_translate3f(x, y, 0.0f);
	gs_draw_sprite(NULL, 0, (uint32_t)(w + 0.5f), (uint32_t)(h + 0.5f));
	gs_matrix_pop();
}

static void color_a_vec4(struct vec4 *v, uint32_t abgr, float opacidad_extra, bool linear)
{
	if (linear)
		vec4_from_rgba_srgb(v, abgr);
	else
		vec4_from_rgba(v, abgr);
	v->w *= opacidad_extra;
	/* El efecto Solid espera color premultiplicado por alfa. */
	v->x *= v->w;
	v->y *= v->w;
	v->z *= v->w;
}

static void zonas_render(void *data, gs_effect_t *effect)
{
	UNUSED_PARAMETER(effect);
	struct zonas_tiktok *z = data;
	if (z->ocultar_en_vivo && z->salida_activa)
		return;

	float ancho = (float)zonas_width(z);
	float alto = (float)zonas_height(z);
	if (ancho <= 0.0f || alto <= 0.0f)
		return;

	struct zonas_config cfg = {
		.zona_arriba = z->zona_arriba,
		.zona_comentarios = z->zona_comentarios,
		.zona_botones = z->zona_botones,
		.arriba_alto = z->arriba_alto,
		.comentarios_alto = z->comentarios_alto,
		.comentarios_ancho = z->comentarios_ancho,
		.botones_ancho = z->botones_ancho,
		.botones_desde = z->botones_desde,
	};
	struct zona_rect zonas[3];
	struct zona_rect libre;
	struct zona_rect recortes[2];
	size_t n_recortes = 0;
	size_t n = z->dispositivo ? zonas_dispositivo_calcular(z->dispositivo, ancho, alto, zonas, 3, recortes,
							       &n_recortes, &libre)
				  : zonas_tiktok_calcular(&cfg, ancho, alto, zonas, 3, &libre);
	if (!z->mostrar_recortes)
		n_recortes = 0;

	const bool linear = gs_get_linear_srgb();
	const bool srgb_previo = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(linear);

	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	gs_eparam_t *param_color = gs_effect_get_param_by_name(solid, "color");
	gs_technique_t *tech = gs_effect_get_technique(solid, "Solid");

	gs_blend_state_push();
	gs_enable_blending(true);
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);

	struct vec4 c;
	if (n_recortes > 0) {
		color_a_vec4(&c, COLOR_RECORTE, 0.8f, linear);
		gs_effect_set_vec4(param_color, &c);
		gs_technique_begin(tech);
		gs_technique_begin_pass(tech, 0);
		for (size_t i = 0; i < n_recortes; i++)
			dibujar_rect(recortes[i].x, recortes[i].y, recortes[i].w, recortes[i].h);
		gs_technique_end_pass(tech);
		gs_technique_end(tech);
	}

	color_a_vec4(&c, z->color, z->opacidad, linear);
	gs_effect_set_vec4(param_color, &c);
	gs_technique_begin(tech);
	gs_technique_begin_pass(tech, 0);
	for (size_t i = 0; i < n; i++)
		dibujar_rect(zonas[i].x, zonas[i].y, zonas[i].w, zonas[i].h);
	gs_technique_end_pass(tech);
	gs_technique_end(tech);

	if (z->mostrar_libre && libre.w > 0.0f && libre.h > 0.0f) {
		float g = alto / 320.0f; /* grosor del marco: ~6 px en 1920 de alto */
		if (g < 2.0f)
			g = 2.0f;
		color_a_vec4(&c, COLOR_LIBRE, 0.9f, linear);
		gs_effect_set_vec4(param_color, &c);
		gs_technique_begin(tech);
		gs_technique_begin_pass(tech, 0);
		dibujar_rect(libre.x, libre.y, libre.w, g);
		dibujar_rect(libre.x, libre.y + libre.h - g, libre.w, g);
		dibujar_rect(libre.x, libre.y + g, g, libre.h - 2.0f * g);
		dibujar_rect(libre.x + libre.w - g, libre.y + g, g, libre.h - 2.0f * g);
		gs_technique_end_pass(tech);
		gs_technique_end(tech);
	}

	gs_blend_state_pop();
	gs_enable_framebuffer_srgb(srgb_previo);
}

struct obs_source_info zonas_tiktok_info = {
	.id = "novafx_zonas_tiktok",
	.type = OBS_SOURCE_TYPE_INPUT,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_SRGB,
	.icon_type = OBS_ICON_TYPE_CUSTOM,
	.get_name = zonas_get_name,
	.create = zonas_create,
	.destroy = zonas_destroy,
	.update = zonas_update,
	.get_defaults = zonas_defaults,
	.get_properties = zonas_properties,
	.get_width = zonas_width,
	.get_height = zonas_height,
	.video_tick = zonas_tick,
	.video_render = zonas_render,
};
