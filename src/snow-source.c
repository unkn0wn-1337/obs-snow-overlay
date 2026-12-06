#include <obs-module.h>
#include <graphics/graphics.h>
#include <graphics/matrix4.h>
#include <graphics/vec2.h>
#include <graphics/vec3.h>
#include <graphics/vec4.h>
#include <util/bmem.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include <math.h>

#define T(key) obs_module_text(key)
#define WEBSITE_URL "https://unkn0wn1337.de/"
#define SOURCE_ID "snow_source"

static const char *snow_effect_code =
	"uniform float4x4 ViewProj;\n"
	"uniform float4 flake_color;\n"
	"uniform float softness;\n"
	"struct VertData { float4 pos : POSITION; float4 color : COLOR; float2 uv : TEXCOORD0; };\n"
	"VertData VSDefault(VertData v_in)\n"
	"{\n"
	"	VertData v_out;\n"
	"	v_out.pos = mul(float4(v_in.pos.xyz, 1.0), ViewProj);\n"
	"	v_out.color = v_in.color;\n"
	"	v_out.uv = v_in.uv;\n"
	"	return v_out;\n"
	"}\n"
	"float4 PSFlake(VertData v_in) : TARGET\n"
	"{\n"
	"	float2 d = v_in.uv * 2.0 - 1.0;\n"
	"	float falloff = saturate(1.0 - dot(d, d));\n"
	"	float alpha = pow(falloff, softness) * v_in.color.a * flake_color.a;\n"
	"	return float4(flake_color.rgb, alpha);\n"
	"}\n"
	"technique Draw { pass { vertex_shader = VSDefault(v_in); pixel_shader = PSFlake(v_in); } }\n";

enum layer_mode { LAYER_ALL, LAYER_BACKGROUND, LAYER_FOREGROUND };
enum avoid_target { AVOID_TARGET_SOURCE, AVOID_TARGET_MANUAL };
enum avoid_behavior { AVOID_REPEL, AVOID_HIDE, AVOID_LAND };
enum spawn_mode { SPAWN_ANYWHERE, SPAWN_TOP, SPAWN_ABOVE };

struct flake {
	float x;
	float y;
	float size;
	float depth;
	float fall;
	float sway_amount;
	float sway_speed;
	float phase;
	float alpha;
	bool alive;
	bool hidden;
};

struct snow_source {
	obs_source_t *source;
	gs_effect_t *effect;
	gs_vertbuffer_t *vertex_buffer;
	struct flake *flakes;
	uint32_t flake_count;
	obs_hotkey_pair_id hotkey_pair;

	uint32_t count;
	uint32_t width;
	uint32_t height;
	float min_size;
	float max_size;
	float speed;
	float wind;
	float sway;
	float opacity;
	float softness;
	bool gusts;
	bool depth;
	struct vec4 color;

	int layer_mode;
	float layer_split;

	bool fade_enabled;
	float fade_in;
	bool start_from_top;
	float fade_level;

	bool avoid_enabled;
	int avoid_target;
	int avoid_behavior;
	char avoid_source_name[256];
	float avoid_rect_x;
	float avoid_rect_y;
	float avoid_rect_width;
	float avoid_rect_height;
	float avoid_padding;
	float avoid_strength;
	bool avoid_valid;
	struct vec2 avoid_min;
	struct vec2 avoid_max;
	float avoid_timer;

	float time;
	bool snowing;
	volatile bool needs_reset;
	volatile bool pending_show;
	volatile bool pending_start;
	volatile bool pending_stop;
};

struct avoid_search {
	struct snow_source *snow;
	bool found;
	struct vec2 min;
	struct vec2 max;
};

static const float quad_u[6] = {0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f};
static const float quad_v[6] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f};

static float random_range(float min, float max)
{
	return min + ((float)rand() / (float)RAND_MAX) * (max - min);
}

static float sample_depth(struct snow_source *s)
{
	float low = 0.0f;
	float high = 1.0f;

	if (s->layer_mode == LAYER_BACKGROUND)
		high = s->layer_split;
	else if (s->layer_mode == LAYER_FOREGROUND)
		low = s->layer_split;

	if (!s->depth)
		return s->layer_mode == LAYER_ALL ? 0.6f : (low + high) * 0.5f;

	return low + powf(random_range(0.0f, 1.0f), 1.6f) * (high - low);
}

static void reset_flake(struct snow_source *s, struct flake *f, enum spawn_mode mode)
{
	float w = (float)s->width;
	float h = (float)s->height;
	float depth = sample_depth(s);

	f->depth = depth;
	f->size = s->min_size + (s->max_size - s->min_size) * depth;
	f->x = random_range(-50.0f, w + 50.0f);

	if (mode == SPAWN_ANYWHERE)
		f->y = random_range(-h, h);
	else if (mode == SPAWN_ABOVE)
		f->y = random_range(-h, -10.0f);
	else
		f->y = random_range(-60.0f, -10.0f);

	f->fall = 40.0f + depth * 120.0f;
	f->sway_amount = random_range(0.3f, 1.2f);
	f->sway_speed = random_range(0.3f, 1.2f);
	f->phase = random_range(0.0f, 6.2831853f);
	f->alpha = s->depth ? 0.35f + depth * 0.65f : 1.0f;
	f->alive = true;
	f->hidden = false;
}

static void rebuild_buffer(struct snow_source *s)
{
	uint32_t vertex_count = s->flake_count * 6;

	obs_enter_graphics();
	gs_vertexbuffer_destroy(s->vertex_buffer);
	s->vertex_buffer = NULL;

	if (vertex_count) {
		struct gs_vb_data *data = gs_vbdata_create();
		data->num = vertex_count;
		data->points = bzalloc(sizeof(struct vec3) * vertex_count);
		data->colors = bzalloc(sizeof(uint32_t) * vertex_count);
		data->num_tex = 1;
		data->tvarray = bzalloc(sizeof(struct gs_tvertarray));
		data->tvarray[0].width = 2;
		data->tvarray[0].array = bzalloc(sizeof(struct vec2) * vertex_count);
		s->vertex_buffer = gs_vertexbuffer_create(data, GS_DYNAMIC);
	}

	obs_leave_graphics();
}

static void reset_flakes(struct snow_source *s)
{
	bfree(s->flakes);
	s->flake_count = s->count;
	s->flakes = bzalloc(sizeof(struct flake) * s->flake_count);

	for (uint32_t i = 0; i < s->flake_count; i++) {
		reset_flake(s, &s->flakes[i], SPAWN_ANYWHERE);
		s->flakes[i].alive = s->snowing;
	}

	rebuild_buffer(s);
}

static void scatter_above(struct snow_source *s)
{
	for (uint32_t i = 0; i < s->flake_count; i++) {
		reset_flake(s, &s->flakes[i], SPAWN_ABOVE);
		s->flakes[i].alive = s->snowing;
	}
}

static void item_bounds(obs_sceneitem_t *item, struct vec2 *min, struct vec2 *max)
{
	struct matrix4 transform;
	obs_sceneitem_get_box_transform(item, &transform);

	vec2_set(min, FLT_MAX, FLT_MAX);
	vec2_set(max, -FLT_MAX, -FLT_MAX);

	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 2; j++) {
			struct vec3 point;
			vec3_set(&point, (float)i, (float)j, 0.0f);
			vec3_transform(&point, &point, &transform);
			min->x = fminf(min->x, point.x);
			min->y = fminf(min->y, point.y);
			max->x = fmaxf(max->x, point.x);
			max->y = fmaxf(max->y, point.y);
		}
	}
}

static bool find_avoid_item(void *param, obs_source_t *scene_source)
{
	struct avoid_search *search = param;
	struct snow_source *s = search->snow;
	obs_scene_t *scene = obs_scene_from_source(scene_source);

	if (!scene)
		return true;

	obs_sceneitem_t *self_item = obs_scene_find_source(scene, obs_source_get_name(s->source));
	if (!self_item)
		return true;

	obs_sceneitem_t *target_item = obs_scene_find_source(scene, s->avoid_source_name);
	if (!target_item || !obs_sceneitem_visible(target_item))
		return true;

	struct vec2 self_min, self_max, target_min, target_max;
	item_bounds(self_item, &self_min, &self_max);
	item_bounds(target_item, &target_min, &target_max);

	float self_width = self_max.x - self_min.x;
	float self_height = self_max.y - self_min.y;
	if (self_width <= 0.0f || self_height <= 0.0f)
		return true;

	float scale_x = (float)s->width / self_width;
	float scale_y = (float)s->height / self_height;

	vec2_set(&search->min, (target_min.x - self_min.x) * scale_x, (target_min.y - self_min.y) * scale_y);
	vec2_set(&search->max, (target_max.x - self_min.x) * scale_x, (target_max.y - self_min.y) * scale_y);
	search->found = true;
	return false;
}

static void update_avoid_area(struct snow_source *s)
{
	if (!s->avoid_enabled) {
		s->avoid_valid = false;
		return;
	}

	if (s->avoid_target == AVOID_TARGET_MANUAL) {
		vec2_set(&s->avoid_min, s->avoid_rect_x, s->avoid_rect_y);
		vec2_set(&s->avoid_max, s->avoid_rect_x + s->avoid_rect_width, s->avoid_rect_y + s->avoid_rect_height);
		s->avoid_valid = s->avoid_rect_width > 0.0f && s->avoid_rect_height > 0.0f;
		return;
	}

	if (!s->avoid_source_name[0]) {
		s->avoid_valid = false;
		return;
	}

	struct avoid_search search = {0};
	search.snow = s;
	obs_enum_scenes(find_avoid_item, &search);

	s->avoid_valid = search.found;
	if (search.found) {
		s->avoid_min = search.min;
		s->avoid_max = search.max;
	}
}

static bool apply_avoid(struct snow_source *s, struct flake *f, float seconds)
{
	f->hidden = false;

	if (!s->avoid_valid)
		return false;

	float left = s->avoid_min.x - s->avoid_padding;
	float top = s->avoid_min.y - s->avoid_padding;
	float right = s->avoid_max.x + s->avoid_padding;
	float bottom = s->avoid_max.y + s->avoid_padding;

	if (f->x < left || f->x > right || f->y < top || f->y > bottom)
		return false;

	if (s->avoid_behavior == AVOID_HIDE) {
		f->hidden = true;
		return false;
	}

	if (s->avoid_behavior == AVOID_LAND)
		return true;

	float center = (left + right) * 0.5f;
	float push = s->avoid_strength * 400.0f * seconds;
	f->x += f->x < center ? -push : push;
	f->y -= f->fall * s->speed * seconds * 0.6f;
	return false;
}

static const char *snow_get_name(void *unused)
{
	UNUSED_PARAMETER(unused);
	return T("SnowSource");
}

static void snow_update(void *data, obs_data_t *settings)
{
	struct snow_source *s = data;
	uint32_t old_count = s->count;
	uint32_t old_width = s->width;
	uint32_t old_height = s->height;
	bool old_depth = s->depth;
	int old_layer_mode = s->layer_mode;
	float old_layer_split = s->layer_split;

	s->width = (uint32_t)obs_data_get_int(settings, "width");
	s->height = (uint32_t)obs_data_get_int(settings, "height");
	s->count = (uint32_t)obs_data_get_int(settings, "count");
	s->min_size = (float)obs_data_get_double(settings, "min_size");
	s->max_size = (float)obs_data_get_double(settings, "max_size");
	s->speed = (float)obs_data_get_double(settings, "speed");
	s->wind = (float)obs_data_get_double(settings, "wind");
	s->sway = (float)obs_data_get_double(settings, "sway");
	s->opacity = (float)obs_data_get_double(settings, "opacity") / 100.0f;
	s->softness = (float)obs_data_get_double(settings, "softness");
	s->gusts = obs_data_get_bool(settings, "gusts");
	s->depth = obs_data_get_bool(settings, "depth");
	vec4_from_rgba(&s->color, (uint32_t)obs_data_get_int(settings, "color"));

	if (s->max_size < s->min_size)
		s->max_size = s->min_size;

	s->layer_mode = (int)obs_data_get_int(settings, "layer_mode");
	s->layer_split = (float)obs_data_get_double(settings, "layer_split") / 100.0f;

	s->fade_enabled = obs_data_get_bool(settings, "fade_enabled");
	s->fade_in = (float)obs_data_get_double(settings, "fade_in");
	s->start_from_top = obs_data_get_bool(settings, "start_from_top");
	if (!s->fade_enabled)
		s->fade_level = 1.0f;

	s->avoid_enabled = obs_data_get_bool(settings, "avoid_enabled");
	s->avoid_target = (int)obs_data_get_int(settings, "avoid_target");
	s->avoid_behavior = (int)obs_data_get_int(settings, "avoid_behavior");
	strncpy(s->avoid_source_name, obs_data_get_string(settings, "avoid_source"), sizeof(s->avoid_source_name) - 1);
	s->avoid_rect_x = (float)obs_data_get_int(settings, "avoid_x");
	s->avoid_rect_y = (float)obs_data_get_int(settings, "avoid_y");
	s->avoid_rect_width = (float)obs_data_get_int(settings, "avoid_width");
	s->avoid_rect_height = (float)obs_data_get_int(settings, "avoid_height");
	s->avoid_padding = (float)obs_data_get_int(settings, "avoid_padding");
	s->avoid_strength = (float)obs_data_get_double(settings, "avoid_strength");
	s->avoid_timer = 0.0f;

	if (old_count != s->count || old_width != s->width || old_height != s->height || old_depth != s->depth ||
	    old_layer_mode != s->layer_mode || old_layer_split != s->layer_split || !s->flakes)
		s->needs_reset = true;
}

static bool hotkey_start(void *data, obs_hotkey_pair_id id, obs_hotkey_t *hotkey, bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);
	struct snow_source *s = data;

	if (!pressed || s->snowing)
		return false;

	s->pending_start = true;
	return true;
}

static bool hotkey_stop(void *data, obs_hotkey_pair_id id, obs_hotkey_t *hotkey, bool pressed)
{
	UNUSED_PARAMETER(id);
	UNUSED_PARAMETER(hotkey);
	struct snow_source *s = data;

	if (!pressed || !s->snowing)
		return false;

	s->pending_stop = true;
	return true;
}

static void *snow_create(obs_data_t *settings, obs_source_t *source)
{
	struct snow_source *s = bzalloc(sizeof(struct snow_source));
	s->source = source;
	s->snowing = true;
	s->fade_level = 1.0f;

	char *error = NULL;
	obs_enter_graphics();
	s->effect = gs_effect_create(snow_effect_code, "snow_overlay.effect", &error);
	obs_leave_graphics();

	if (!s->effect)
		blog(LOG_WARNING, "[obs-snow-overlay] failed to compile shader: %s", error ? error : "unknown");
	bfree(error);

	s->hotkey_pair = obs_hotkey_pair_register_source(source, "snow_overlay.start", T("HotkeyStart"),
							 "snow_overlay.stop", T("HotkeyStop"), hotkey_start,
							 hotkey_stop, s, s);

	snow_update(s, settings);
	return s;
}

static void snow_destroy(void *data)
{
	struct snow_source *s = data;

	obs_hotkey_pair_unregister(s->hotkey_pair);

	obs_enter_graphics();
	gs_vertexbuffer_destroy(s->vertex_buffer);
	gs_effect_destroy(s->effect);
	obs_leave_graphics();

	bfree(s->flakes);
	bfree(s);
}

static void snow_show(void *data)
{
	struct snow_source *s = data;
	s->pending_show = true;
}

static float current_wind(struct snow_source *s)
{
	if (!s->gusts)
		return s->wind;

	float strength = fabsf(s->wind) > 0.0f ? fabsf(s->wind) : 0.3f;
	return s->wind + sinf(s->time * 0.3f) * 0.6f * strength + sinf(s->time * 1.1f) * 0.25f;
}

static void snow_tick(void *data, float seconds)
{
	struct snow_source *s = data;

	if (s->needs_reset) {
		s->needs_reset = false;
		reset_flakes(s);
	}

	if (s->pending_show) {
		s->pending_show = false;
		if (s->fade_enabled) {
			s->fade_level = 0.0f;
			if (s->start_from_top)
				scatter_above(s);
		}
	}

	if (s->pending_start) {
		s->pending_start = false;
		s->snowing = true;
		for (uint32_t i = 0; i < s->flake_count; i++) {
			if (!s->flakes[i].alive)
				reset_flake(s, &s->flakes[i], SPAWN_ABOVE);
		}
	}

	if (s->pending_stop) {
		s->pending_stop = false;
		s->snowing = false;
	}

	if (seconds > 0.1f)
		seconds = 0.1f;

	s->time += seconds;

	if (s->fade_enabled && s->fade_level < 1.0f)
		s->fade_level = fminf(1.0f, s->fade_level + seconds / fmaxf(s->fade_in, 0.01f));
	else if (!s->fade_enabled)
		s->fade_level = 1.0f;

	s->avoid_timer -= seconds;
	if (s->avoid_timer <= 0.0f) {
		s->avoid_timer = 0.25f;
		update_avoid_area(s);
	}

	float w = (float)s->width;
	float h = (float)s->height;
	float wind = current_wind(s);

	for (uint32_t i = 0; i < s->flake_count; i++) {
		struct flake *f = &s->flakes[i];

		if (!f->alive)
			continue;

		f->phase += f->sway_speed * seconds;
		f->x += (sinf(f->phase) * f->sway_amount * s->sway + wind * (0.5f + f->depth)) * 60.0f * seconds;
		f->y += f->fall * s->speed * seconds;

		bool landed = apply_avoid(s, f, seconds);

		if (landed || f->y > h + 20.0f) {
			if (s->snowing)
				reset_flake(s, f, SPAWN_TOP);
			else
				f->alive = false;
			continue;
		}

		if (f->x > w + 60.0f)
			f->x = -50.0f;
		else if (f->x < -60.0f)
			f->x = w + 50.0f;
	}
}

static void fill_buffer(struct snow_source *s)
{
	struct gs_vb_data *data = gs_vertexbuffer_get_data(s->vertex_buffer);
	struct vec3 *points = data->points;
	struct vec2 *uvs = data->tvarray[0].array;
	uint32_t *colors = data->colors;

	for (uint32_t i = 0; i < s->flake_count; i++) {
		struct flake *f = &s->flakes[i];
		float half = f->size * 1.2f;
		float visible = f->alive && !f->hidden ? f->alpha : 0.0f;
		uint32_t alpha = (uint32_t)(visible * 255.0f) & 0xFF;
		uint32_t color = (alpha << 24) | 0x00FFFFFF;

		for (uint32_t c = 0; c < 6; c++) {
			uint32_t index = i * 6 + c;
			vec3_set(&points[index], f->x - half + quad_u[c] * half * 2.0f,
				 f->y - half + quad_v[c] * half * 2.0f, 0.0f);
			vec2_set(&uvs[index], quad_u[c], quad_v[c]);
			colors[index] = color;
		}
	}

	gs_vertexbuffer_flush(s->vertex_buffer);
}

static void snow_render(void *data, gs_effect_t *unused)
{
	UNUSED_PARAMETER(unused);
	struct snow_source *s = data;

	if (!s->effect || !s->vertex_buffer || !s->flake_count)
		return;

	fill_buffer(s);

	struct vec4 color = s->color;
	color.w = s->opacity * s->fade_level;

	gs_effect_set_vec4(gs_effect_get_param_by_name(s->effect, "flake_color"), &color);
	gs_effect_set_float(gs_effect_get_param_by_name(s->effect, "softness"), s->softness);

	gs_blend_state_push();
	gs_enable_blending(true);
	gs_blend_function(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA);

	gs_load_vertexbuffer(s->vertex_buffer);
	gs_load_indexbuffer(NULL);

	while (gs_effect_loop(s->effect, "Draw"))
		gs_draw(GS_TRIS, 0, s->flake_count * 6);

	gs_load_vertexbuffer(NULL);
	gs_blend_state_pop();
}

static uint32_t snow_get_width(void *data)
{
	return ((struct snow_source *)data)->width;
}

static uint32_t snow_get_height(void *data)
{
	return ((struct snow_source *)data)->height;
}

static void snow_get_defaults(obs_data_t *settings)
{
	obs_data_set_default_int(settings, "width", 1920);
	obs_data_set_default_int(settings, "height", 1080);
	obs_data_set_default_int(settings, "count", 300);
	obs_data_set_default_double(settings, "min_size", 1.5);
	obs_data_set_default_double(settings, "max_size", 5.0);
	obs_data_set_default_int(settings, "color", 0xFFFFFFFF);
	obs_data_set_default_double(settings, "opacity", 90.0);
	obs_data_set_default_double(settings, "softness", 2.0);
	obs_data_set_default_double(settings, "speed", 1.0);
	obs_data_set_default_double(settings, "wind", 0.3);
	obs_data_set_default_bool(settings, "gusts", true);
	obs_data_set_default_double(settings, "sway", 1.0);
	obs_data_set_default_bool(settings, "depth", true);
	obs_data_set_default_int(settings, "layer_mode", LAYER_ALL);
	obs_data_set_default_double(settings, "layer_split", 50.0);
	obs_data_set_default_bool(settings, "fade_enabled", true);
	obs_data_set_default_double(settings, "fade_in", 3.0);
	obs_data_set_default_bool(settings, "start_from_top", true);
	obs_data_set_default_bool(settings, "avoid_enabled", false);
	obs_data_set_default_int(settings, "avoid_target", AVOID_TARGET_SOURCE);
	obs_data_set_default_string(settings, "avoid_source", "");
	obs_data_set_default_int(settings, "avoid_x", 1440);
	obs_data_set_default_int(settings, "avoid_y", 700);
	obs_data_set_default_int(settings, "avoid_width", 440);
	obs_data_set_default_int(settings, "avoid_height", 340);
	obs_data_set_default_int(settings, "avoid_padding", 10);
	obs_data_set_default_int(settings, "avoid_behavior", AVOID_REPEL);
	obs_data_set_default_double(settings, "avoid_strength", 1.0);
}

static bool add_source_name(void *param, obs_source_t *source)
{
	obs_property_t *list = param;
	const char *id = obs_source_get_id(source);
	uint32_t flags = obs_source_get_output_flags(source);

	if (!(flags & OBS_SOURCE_VIDEO) || (id && strcmp(id, SOURCE_ID) == 0))
		return true;

	const char *name = obs_source_get_name(source);
	obs_property_list_add_string(list, name, name);
	return true;
}

static bool layer_mode_modified(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	bool split_visible = obs_data_get_int(settings, "layer_mode") != LAYER_ALL;
	obs_property_set_visible(obs_properties_get(props, "layer_split"), split_visible);
	return true;
}

static bool avoid_modified(obs_properties_t *props, obs_property_t *property, obs_data_t *settings)
{
	UNUSED_PARAMETER(property);
	bool manual = obs_data_get_int(settings, "avoid_target") == AVOID_TARGET_MANUAL;
	bool repel = obs_data_get_int(settings, "avoid_behavior") == AVOID_REPEL;

	obs_property_set_visible(obs_properties_get(props, "avoid_source"), !manual);
	obs_property_set_visible(obs_properties_get(props, "avoid_x"), manual);
	obs_property_set_visible(obs_properties_get(props, "avoid_y"), manual);
	obs_property_set_visible(obs_properties_get(props, "avoid_width"), manual);
	obs_property_set_visible(obs_properties_get(props, "avoid_height"), manual);
	obs_property_set_visible(obs_properties_get(props, "avoid_strength"), repel);
	return true;
}

static bool open_website_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(props);
	UNUSED_PARAMETER(property);
	UNUSED_PARAMETER(data);
	return false;
}

static obs_properties_t *snow_get_properties(void *unused)
{
	UNUSED_PARAMETER(unused);
	obs_properties_t *props = obs_properties_create();
	obs_property_t *p;

	obs_properties_t *general = obs_properties_create();
	obs_properties_add_int(general, "width", T("Width"), 1, 7680, 1);
	obs_properties_add_int(general, "height", T("Height"), 1, 4320, 1);
	obs_properties_add_int_slider(general, "count", T("Count"), 1, 5000, 1);
	obs_properties_add_group(props, "group_general", T("GroupGeneral"), OBS_GROUP_NORMAL, general);

	obs_properties_t *appearance = obs_properties_create();
	obs_properties_add_float_slider(appearance, "min_size", T("MinSize"), 0.5, 30.0, 0.1);
	obs_properties_add_float_slider(appearance, "max_size", T("MaxSize"), 0.5, 30.0, 0.1);
	obs_properties_add_color(appearance, "color", T("Color"));
	obs_properties_add_float_slider(appearance, "opacity", T("Opacity"), 0.0, 100.0, 1.0);
	obs_properties_add_float_slider(appearance, "softness", T("Softness"), 0.5, 6.0, 0.1);
	obs_properties_add_group(props, "group_appearance", T("GroupAppearance"), OBS_GROUP_NORMAL, appearance);

	obs_properties_t *motion = obs_properties_create();
	obs_properties_add_float_slider(motion, "speed", T("Speed"), 0.1, 10.0, 0.1);
	obs_properties_add_float_slider(motion, "wind", T("Wind"), -10.0, 10.0, 0.1);
	obs_properties_add_bool(motion, "gusts", T("Gusts"));
	obs_properties_add_float_slider(motion, "sway", T("Sway"), 0.0, 5.0, 0.1);
	obs_properties_add_group(props, "group_motion", T("GroupMotion"), OBS_GROUP_NORMAL, motion);

	obs_properties_t *layer = obs_properties_create();
	obs_properties_add_bool(layer, "depth", T("Depth"));
	p = obs_properties_add_list(layer, "layer_mode", T("LayerMode"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, T("LayerAll"), LAYER_ALL);
	obs_property_list_add_int(p, T("LayerBackground"), LAYER_BACKGROUND);
	obs_property_list_add_int(p, T("LayerForeground"), LAYER_FOREGROUND);
	obs_property_set_modified_callback(p, layer_mode_modified);
	obs_properties_add_float_slider(layer, "layer_split", T("LayerSplit"), 5.0, 95.0, 1.0);
	obs_properties_add_group(props, "group_layer", T("GroupLayer"), OBS_GROUP_NORMAL, layer);

	obs_properties_t *fade = obs_properties_create();
	obs_properties_add_float_slider(fade, "fade_in", T("FadeIn"), 0.1, 30.0, 0.1);
	obs_properties_add_bool(fade, "start_from_top", T("StartFromTop"));
	obs_properties_add_group(props, "fade_enabled", T("GroupFade"), OBS_GROUP_CHECKABLE, fade);

	obs_properties_t *avoid = obs_properties_create();
	p = obs_properties_add_list(avoid, "avoid_target", T("AvoidTarget"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, T("AvoidTargetSource"), AVOID_TARGET_SOURCE);
	obs_property_list_add_int(p, T("AvoidTargetManual"), AVOID_TARGET_MANUAL);
	obs_property_set_modified_callback(p, avoid_modified);
	p = obs_properties_add_list(avoid, "avoid_source", T("AvoidSource"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	obs_property_list_add_string(p, T("SelectSource"), "");
	obs_enum_sources(add_source_name, p);
	obs_properties_add_int(avoid, "avoid_x", T("AvoidX"), -7680, 7680, 1);
	obs_properties_add_int(avoid, "avoid_y", T("AvoidY"), -4320, 4320, 1);
	obs_properties_add_int(avoid, "avoid_width", T("AvoidWidth"), 0, 7680, 1);
	obs_properties_add_int(avoid, "avoid_height", T("AvoidHeight"), 0, 4320, 1);
	obs_properties_add_int_slider(avoid, "avoid_padding", T("AvoidPadding"), 0, 300, 1);
	p = obs_properties_add_list(avoid, "avoid_behavior", T("AvoidBehavior"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, T("AvoidRepel"), AVOID_REPEL);
	obs_property_list_add_int(p, T("AvoidHide"), AVOID_HIDE);
	obs_property_list_add_int(p, T("AvoidLand"), AVOID_LAND);
	obs_property_set_modified_callback(p, avoid_modified);
	obs_properties_add_float_slider(avoid, "avoid_strength", T("AvoidStrength"), 0.1, 5.0, 0.1);
	obs_properties_add_group(props, "avoid_enabled", T("GroupAvoid"), OBS_GROUP_CHECKABLE, avoid);

	obs_properties_t *credits = obs_properties_create();
	obs_properties_add_text(credits, "credits_text", T("Credits"), OBS_TEXT_INFO);
	p = obs_properties_add_button(credits, "open_website", T("OpenWebsite"), open_website_clicked);
	obs_property_button_set_type(p, OBS_BUTTON_URL);
	obs_property_button_set_url(p, WEBSITE_URL);
	obs_properties_add_group(props, "group_credits", T("GroupCredits"), OBS_GROUP_NORMAL, credits);

	return props;
}

struct obs_source_info snow_source_info = {
	.id = SOURCE_ID,
	.type = OBS_SOURCE_TYPE_INPUT,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW,
	.get_name = snow_get_name,
	.create = snow_create,
	.destroy = snow_destroy,
	.update = snow_update,
	.get_defaults = snow_get_defaults,
	.get_properties = snow_get_properties,
	.show = snow_show,
	.video_tick = snow_tick,
	.video_render = snow_render,
	.get_width = snow_get_width,
	.get_height = snow_get_height,
	.icon_type = OBS_ICON_TYPE_CUSTOM,
};
