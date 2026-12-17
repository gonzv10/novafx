/*
 * Prueba de render real: arranca libobs sin interfaz, carga el plugin, dibuja la fuente
 * sobre un lienzo de 1080x1920 y guarda la imagen como PPM.
 *
 * Linux con X11 (sirve Xvfb):
 *   cc -std=gnu11 -I/usr/include/obs tests/render-test.c -lobs -lX11 -o render-test
 *   xvfb-run ./render-test build_x86_64/novafx.so data salida.ppm [plantilla=iphone-12 | sin_libre]
 */
#include <obs.h>
#include <obs-module.h>
#include <obs-nix-platform.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <string.h>

#define W 1080
#define H 1920

int main(int argc, char **argv)
{
	if (argc < 4) {
		fprintf(stderr, "uso: %s plugin.so carpeta_data salida.ppm [plantilla=ID | sin_libre]\n", argv[0]);
		return 2;
	}
	Display *dpy = XOpenDisplay(NULL);
	if (!dpy) {
		fprintf(stderr, "sin pantalla X\n");
		return 2;
	}
	obs_set_nix_platform(OBS_NIX_PLATFORM_X11_EGL);
	obs_set_nix_platform_display(dpy);
	if (!obs_startup("es-ES", NULL, NULL))
		return 3;

	struct obs_video_info ovi = {0};
	ovi.graphics_module = "libobs-opengl";
	ovi.fps_num = 30;
	ovi.fps_den = 1;
	ovi.base_width = ovi.output_width = W;
	ovi.base_height = ovi.output_height = H;
	ovi.output_format = VIDEO_FORMAT_RGBA;
	ovi.colorspace = VIDEO_CS_709;
	ovi.range = VIDEO_RANGE_FULL;
	ovi.scale_type = OBS_SCALE_BICUBIC;
	ovi.gpu_conversion = true;
	int r = obs_reset_video(&ovi);
	if (r != OBS_VIDEO_SUCCESS) {
		fprintf(stderr, "obs_reset_video fallo: %d\n", r);
		return 4;
	}

	obs_module_t *mod = NULL;
	if (obs_open_module(&mod, argv[1], argv[2]) != MODULE_SUCCESS || !obs_init_module(mod)) {
		fprintf(stderr, "no se pudo cargar el plugin\n");
		return 5;
	}

	obs_data_t *settings = obs_data_create();
	if (argc > 4 && strcmp(argv[4], "sin_libre") == 0)
		obs_data_set_bool(settings, "mostrar_libre", false);
	if (argc > 4 && strncmp(argv[4], "plantilla=", 10) == 0)
		obs_data_set_string(settings, "plantilla", argv[4] + 10);
	obs_source_t *src = obs_source_create("novafx_zonas_tiktok", "zonas", settings, NULL);
	obs_data_release(settings);
	if (!src) {
		fprintf(stderr, "no se pudo crear la fuente\n");
		return 6;
	}
	printf("fuente: %s, %ux%u\n", obs_source_get_display_name("novafx_zonas_tiktok"), obs_source_get_width(src),
	       obs_source_get_height(src));

	obs_enter_graphics();
	gs_texrender_t *tr = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	gs_stagesurf_t *stage = gs_stagesurface_create(W, H, GS_RGBA);
	if (gs_texrender_begin(tr, W, H)) {
		struct vec4 fondo;
		vec4_set(&fondo, 0.18f, 0.20f, 0.24f, 1.0f); /* gris azulado, como un juego de fondo */
		gs_clear(GS_CLEAR_COLOR, &fondo, 0.0f, 0);
		gs_ortho(0.0f, (float)W, 0.0f, (float)H, -100.0f, 100.0f);
		obs_source_video_render(src);
		gs_texrender_end(tr);
	}
	gs_stage_texture(stage, gs_texrender_get_texture(tr));
	uint8_t *datos;
	uint32_t linesize;
	int ok = 0;
	if (gs_stagesurface_map(stage, &datos, &linesize)) {
		FILE *f = fopen(argv[3], "wb");
		fprintf(f, "P6\n%d %d\n255\n", W, H);
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++)
				fwrite(datos + y * linesize + x * 4, 1, 3, f);
		fclose(f);
		gs_stagesurface_unmap(stage);
		ok = 1;
	}
	gs_stagesurface_destroy(stage);
	gs_texrender_destroy(tr);
	obs_leave_graphics();

	obs_source_release(src);
	obs_shutdown();
	XCloseDisplay(dpy);
	printf(ok ? "imagen guardada\n" : "no se pudo leer la imagen\n");
	return ok ? 0 : 7;
}
