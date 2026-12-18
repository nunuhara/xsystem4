/* Copyright (C) 2019 Nunuhara Cabbage <nunuhara@haniwa.technology>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://gnu.org/licenses/>.
 */

#ifndef SYSTEM4_PARTS_INTERNAL_H
#define SYSTEM4_PARTS_INTERNAL_H

#include <cglm/types.h>
#include "gfx/gfx.h"
#include "gfx/font.h"
#include "queue.h"
#include "scene.h"
#include "swf.h"

typedef struct cJSON cJSON;
struct string;
struct hash_table;

// NOTE: actual value is +1
enum parts_state {
	PARTS_STATE_DEFAULT = 0,
	PARTS_STATE_HOVERED = 1,
	PARTS_STATE_CLICKED = 2,
#define PARTS_NR_STATES 3
};

// A widget look is a parts_state value or PARTS_LOOK_DISABLED.
#define PARTS_LOOK_DISABLED PARTS_NR_STATES
#define PARTS_NR_LOOKS (PARTS_NR_STATES + 1)

enum parts_motion_type {
	PARTS_MOTION_POS,
	PARTS_MOTION_ALPHA,
	PARTS_MOTION_CG,
	PARTS_MOTION_HGAUGE_RATE,
	PARTS_MOTION_VGAUGE_RATE,
	PARTS_MOTION_NUMERAL_NUMBER,
	PARTS_MOTION_MAG_X,
	PARTS_MOTION_MAG_Y,
	PARTS_MOTION_ROTATE_X,
	PARTS_MOTION_ROTATE_Y,
	PARTS_MOTION_ROTATE_Z,
	PARTS_MOTION_VIBRATION_SIZE
#define PARTS_NR_MOTION_TYPES (PARTS_MOTION_VIBRATION_SIZE+1)
};

union parts_motion_param {
	int i;
	float f;
	struct {
		int x;
		int y;
	};
};

struct parts_motion {
	TAILQ_ENTRY(parts_motion) entry;
	enum parts_motion_type type;
	union parts_motion_param begin;
	union parts_motion_param end;
	int begin_time;
	int end_time;
};

TAILQ_HEAD(parts_motion_list, parts_motion);

struct sound_motion {
	TAILQ_ENTRY(sound_motion) entry;
	int begin_time;
	int sound_no;
	struct string *sound_name;
	bool played;
};

struct parts_text_char {
	Texture t;
	char ch[4];
	int advance;
	Point off;
};

struct parts_text_line {
	struct parts_text_char *chars;
	int nr_chars;
	unsigned height;
	float width;
};

// A sprite is the content of one state of a parts. Each state of a parts can
// have a different sprite type. Save data stores these values.
enum parts_sprite_type {
	PARTS_SPRITE_NONE = 0,
	PARTS_SPRITE_CG = 1,
	PARTS_SPRITE_TEXT = 2,
	PARTS_SPRITE_ANIMATION = 3,
	PARTS_SPRITE_NUMERAL = 4,
	PARTS_SPRITE_HGAUGE = 5,
	PARTS_SPRITE_VGAUGE = 6,
	PARTS_SPRITE_CONSTRUCTION_PROCESS = 7,
	PARTS_SPRITE_FLASH = 8,
	PARTS_SPRITE_FLAT = 9,
	PARTS_SPRITE_MOVIE = 10,
	PARTS_SPRITE_RECT_DETECTION = 11,
	PARTS_SPRITE_3DLAYER = 13,
#define PARTS_NR_SPRITE_TYPES (PARTS_SPRITE_3DLAYER+1)
};

struct parts_common {
	Texture texture;
	int w, h;
	Point origin_offset;
	Rectangle hitbox;
	Rectangle surface_area;
};

struct parts_cg {
	struct parts_common common;
	int no;
	struct string *name;
};

struct parts_text {
	struct parts_common common;
	unsigned nr_lines;
	struct parts_text_line *lines;
	int line_space;
	struct { float x; int y; } cursor;
	struct text_style ts;
	float x_offset;
	bool use_float_coordinates;
};

struct parts_animation {
	struct parts_common common;
	struct string *cg_name;
	unsigned start_no;
	unsigned nr_frames;
	Texture *frames;
	unsigned frame_time;
	unsigned elapsed;
	unsigned current_frame;
};

enum parts_numeral_font_type {
	// each digit has a separate CG (only first CG number stored in `cg_no` member)
	PARTS_NUMERAL_FONT_SEPARATE = 0,
	// digits packed into single CG
	PARTS_NUMERAL_FONT_COMBINED = 1,
	// each digit has a separate CG (CG numbers stored in `width` member)
	PARTS_NUMERAL_FONT_SEPARATE2 = 2,
	// digits rendered with a font (`ts` and `full_width` members)
	PARTS_NUMERAL_FONT_TEXT = 3,
};

struct parts_numeral_font {
	enum parts_numeral_font_type type;
	int cg_no;
	int width[12];
	struct text_style ts;
	bool full_width;
	Texture cg[12];
};

struct parts_numeral {
	struct parts_common common;
	bool have_num;
	int num;
	int space;
	int show_comma;
	int length;
	int font_no;
	bool full_width;
};

struct parts_gauge {
	struct parts_common common;
	Texture cg;
	int cg_no;
	float rate;
};

// Serialized in save data. Do not reorder.
enum parts_cp_op_type {
	PARTS_CP_CREATE,
	PARTS_CP_CREATE_PIXEL_ONLY,
	PARTS_CP_CG,
	PARTS_CP_FILL,
	PARTS_CP_FILL_ALPHA_COLOR,
	PARTS_CP_FILL_AMAP,
	PARTS_CP_DRAW_RECT,
	PARTS_CP_DRAW_CUT_CG,
	PARTS_CP_COPY_CUT_CG,
	PARTS_CP_DRAW_TEXT,
	PARTS_CP_COPY_TEXT,
	PARTS_CP_GRAY_FILTER,
	PARTS_CP_FILL_WITH_ALPHA,
	PARTS_CP_DRAW_LINE,
#define PARTS_NR_CP_TYPES (PARTS_CP_DRAW_LINE+1)
};

struct parts_cp_create {
	int w;
	int h;
};

struct parts_cp_cg {
	struct string *name;
};

struct parts_cp_fill {
	int x, y, w, h;
	int r, g, b, a;
};

struct parts_cp_line {
	int x1, y1, x2, y2;
	int r, g, b, a;
};

struct parts_cp_cut_cg {
	struct string *cg_name;
	int dx, dy, dw, dh;
	int sx, sy, sw, sh;
	int interp_type;
};

struct parts_cp_text {
	struct string *text;
	int x, y;
	int line_space;
	float x_offset;
	struct text_style style;
};

struct parts_cp_filter {
	int x, y, w, h;
	bool full_size;
};

struct parts_cp_op {
	TAILQ_ENTRY(parts_cp_op) entry;
	enum parts_cp_op_type type;
	union {
		struct parts_cp_create create;
		struct parts_cp_cg cg;
		struct parts_cp_fill fill;
		struct parts_cp_line line;
		struct parts_cp_cut_cg cut_cg;
		struct parts_cp_text text;
		struct parts_cp_filter filter;
	};
};

struct parts_construction_process {
	struct parts_common common;
	TAILQ_HEAD(, parts_cp_op) ops;
	// The last op applied to the texture. Build resumes after it.
	struct parts_cp_op *last_built;
};

enum parts_flash_blend_mode {
	PARTS_FLASH_BLEND_NORMAL0    = 0,
	PARTS_FLASH_BLEND_NORMAL1    = 1,
	PARTS_FLASH_BLEND_LAYER      = 2,
	PARTS_FLASH_BLEND_MULTIPLY   = 3,
	PARTS_FLASH_BLEND_SCREEN     = 4,
	PARTS_FLASH_BLEND_LIGHTEN    = 5,
	PARTS_FLASH_BLEND_DARKEN     = 6,
	PARTS_FLASH_BLEND_DIFFERENCE = 7,
	PARTS_FLASH_BLEND_ADD        = 8,
	PARTS_FLASH_BLEND_SUBTRACT   = 9,
	PARTS_FLASH_BLEND_INVERT     = 10,
	PARTS_FLASH_BLEND_ALPHA      = 11,
	PARTS_FLASH_BLEND_ERASE      = 12,
	PARTS_FLASH_BLEND_OVERLAY    = 13,
	PARTS_FLASH_BLEND_HARDLIGHT  = 14,
};

enum parts_draw_filter {
	PARTS_DRAW_FILTER_NORMAL   = 0,
	PARTS_DRAW_FILTER_ADDITIVE = 1,
	PARTS_DRAW_FILTER_MULTIPLY = 2,
	PARTS_DRAW_FILTER_SCREEN   = 3,
};

struct parts_flash_object {
	TAILQ_ENTRY(parts_flash_object) entry;
	uint16_t depth;
	uint16_t character_id;
	mat4 matrix;
	struct swf_cxform_with_alpha color_transform;
	enum parts_flash_blend_mode blend_mode;
};

struct parts_flash {
	struct parts_common common;
	struct string *name;
	struct swf *swf;

	struct swf_tag *tag;
	bool has_ended;
	bool stopped;
	unsigned elapsed;
	int current_frame;
	struct hash_table *dictionary;
	struct hash_table *bitmaps;  // bitmap character id -> struct texture *
	struct hash_table *sprites;  // sprite character id -> struct parts_flash_object *
	TAILQ_HEAD(, parts_flash_object) display_list;
};

struct flat_layer_state {
	int current_frame;
	bool stopped;
	bool suppress_advance;
	int jump_target;  // pending jump frame, -1 = none
	// Per-timeline: last matched script key index for change detection
	// (-2 = uninitialized, -1 = no match, >= 0 = key index)
	int *last_script_keys;
	// Per-timeline: child layer state (for TIMELINE libs), NULL otherwise
	struct flat_layer_state **children;
	size_t nr_timelines;
};

// Per-frame CG list for a STOP_MOTION library. lib_indices[k] is
// the library index of the CG to display at frame k.
struct flat_stop_motion_frames {
	int *lib_indices;
	int count;
};

struct parts_flat {
	struct parts_common common;
	struct string *name;
	struct flat *flat;
	bool stopped;
	bool needs_advance;
	unsigned elapsed;
	float update_speed_rate;
	int end_frame;
	int pending_seek_delta;
	struct flat_layer_state *root_state;
	size_t nr_libraries;
	Texture *textures;  // indexed by library index (only CG libs have valid textures)
	// Replacement resource names, indexed by the original CG library index.
	struct string **cg_replacement_names;
	// Indexed by library index. Only entries for STOP_MOTION libraries have lib_indices populated.
	struct flat_stop_motion_frames *stop_motion_frames;
};

struct parts_movie {
	struct parts_common common;
	int sprite_no;  // SACT sprite number used as movie render target
};

enum parts_layout_type {
	PARTS_LAYOUT_FREE       = 0,  // no automatic layout
	PARTS_LAYOUT_VERTICAL   = 1,
	PARTS_LAYOUT_HORIZONTAL = 2,
};

struct parts_layoutbox {
	enum parts_layout_type layout_type;
	bool wrap;
	int wrap_size;
	int align;
	int padding_top;
	int padding_bottom;
	int padding_left;
	int padding_right;
};

struct parts_3dlayer {
	struct parts_common common;
	int plugin;    // ReignEngine plugin handle (-1 = none)
	int sprite_no; // SACT sprite used as render target
};

struct parts_sprite {
	enum parts_sprite_type type;
	union {
		struct parts_common common;
		struct parts_cg cg;
		struct parts_text text;
		struct parts_animation anim;
		struct parts_numeral num;
		struct parts_gauge gauge;
		struct parts_construction_process cproc;
		struct parts_flash flash;
		struct parts_flat flat;
		struct parts_movie movie;
		struct parts_3dlayer layer3d;
	};
};

TAILQ_HEAD(parts_list, parts);

struct parts_params {
	int z;
	Point pos;
	bool show;
	uint8_t alpha;
	struct { float x, y; } scale;
	struct { float x, y, z; } rotation;
	SDL_Color add_color;
	SDL_Color multiply_color;
	int alpha_clipper_parts_no;
};

// A parts of a type other than PARTS_TYPE_SPRITE is a widget. A widget
// has one set of data for all display states, not a sprite for each state.
enum parts_type {
	PARTS_TYPE_BUTTON = 0,
	PARTS_TYPE_CHECKBOX = 1,
	PARTS_TYPE_VSCROLLBAR = 2,
	PARTS_TYPE_HSCROLLBAR = 3,
	PARTS_TYPE_LAYOUTBOX = 8,
	PARTS_TYPE_RADIOBOX = 9,
	PARTS_TYPE_SPRITE = 10,
};

// Appearance shared by buttons and checkboxes.
struct parts_button_style {
	int w, h;
	int r, g, b;
	struct text_style font;
	struct string *cg_name;
	struct string *flat_name;
	struct string *text;
	int text_align;
	int line_space;
};

struct parts_button {
	struct parts_button_style style;
	bool enabled;
};

struct parts_checkbox {
	struct parts_button_style style;
	bool checked;
	bool button_mode;  // Looks like a button.
};

struct parts_radiobox {
	int count;
	int *members;
	bool updating;
};

enum parts_scrollbar_region {
	PARTS_SCROLLBAR_NONE,
	PARTS_SCROLLBAR_LEADING,
	PARTS_SCROLLBAR_TRAILING,
	PARTS_SCROLLBAR_THUMB,
	PARTS_SCROLLBAR_TRACK,
};

struct parts_scrollbar {
	bool horizontal;
	int length;
	int thickness;
	int leading;
	int trailing;
	int total_size;
	int view_size;
	int pos;
	int move_size;
	float rate;
	struct string *cg_name;
	Texture buttons[2][PARTS_NR_LOOKS];  // leading, trailing
	Texture thumb[PARTS_NR_STATES];
	Texture track;
	int thumb_length;
	enum parts_scrollbar_region hover;
	enum parts_scrollbar_region pressed;
	int press_offset;
	int repeat_time;
	float press_rate;
	int notified_pos;
	float notified_rate;
	bool needs_compose;
};

struct parts {
	// The entry of the parts in the scene. It must be the first member. It is
	// not related to sprites[].
	struct sprite sp;
	struct parts_scene *scene;
	enum parts_type type;
	union {
		struct parts_button *button;
		struct parts_checkbox *checkbox;
		struct parts_scrollbar *scrollbar;
		struct parts_radiobox *radiobox;
		struct parts_layoutbox *layoutbox;
	} widget;
	// If nonzero, this parts is hidden while that checkbox parts is unchecked.
	int checkbox_show_link;
	enum parts_state state;
	// If type is not PARTS_TYPE_SPRITE, the widget owns the sprites and
	// keeps its rendered images in them.
	struct parts_sprite sprites[PARTS_NR_STATES];
	TAILQ_ENTRY(parts) parts_list_entry;
	TAILQ_ENTRY(parts) child_list_entry;
	TAILQ_ENTRY(parts) dirty_list_entry;
	struct parts_list children;
	struct parts_params local;
	struct parts_params global;
	struct parts *parent;
	int dirty;
	int no;
	int delegate_index;
	int sprite_deform;
	bool clickable;
	bool pass_cursor;
	bool lock_input_state;
	bool want_save;
	bool draggable;
	int on_cursor_sound;
	int on_click_sound;
	struct string *sound_names[PARTS_NR_STATES];
	int origin_mode;
	int pending_parent;
	int linked_to;
	int linked_from;
	bool is_hovered;
	int hover_time;
	int draw_filter;
	bool message_window;
	int margin_top;
	int margin_bottom;
	int margin_left;
	int margin_right;
	struct parts_motion_list motion;
	int controller_no;
};

#define PARTS_LIST_FOREACH(iter) TAILQ_FOREACH(iter, &parts_main_scene.parts, parts_list_entry)
#define PARTS_LIST_FOREACH_REVERSE(iter) TAILQ_FOREACH_REVERSE(iter, &parts_main_scene.parts, parts_list, parts_list_entry)
#define PARTS_FOREACH_CHILD(iter, parent) TAILQ_FOREACH(iter, &parent->children, child_list_entry)

// parts.c
// Controllers are identified by their position in the stack (0 = bottom). The
// system overlay controller lives outside the stack.
#define PARTS_CONTROLLER_STACK_MAX 10000
#define PARTS_CONTROLLER_SYSTEM_OVERLAY PARTS_CONTROLLER_STACK_MAX

struct parts_controller_stack {
	int nr_controllers;
	int active;  // stack index or PARTS_CONTROLLER_SYSTEM_OVERLAY
	bool hidden[PARTS_CONTROLLER_SYSTEM_OVERLAY + 1];
};

// A set of parts with its own parts numbers and controllers.
struct parts_scene {
	struct parts_list parts;
	struct parts_list dirty;
	struct hash_table *table;
	struct parts_controller_stack ctrl_stack;
};
extern struct parts_scene parts_main_scene;
extern struct parts_scene parts_back_scene;
extern bool parts_multi_controller;

struct parts *parts_scene_try_get(struct parts_scene *scene, int parts_no);
struct parts *parts_scene_get(struct parts_scene *scene, int parts_no);

static inline struct parts *parts_try_get(int parts_no)
{
	return parts_scene_try_get(&parts_main_scene, parts_no);
}

static inline struct parts *parts_get(int parts_no)
{
	return parts_scene_get(&parts_main_scene, parts_no);
}

struct parts_sprite *parts_get_sprite(struct parts *parts, int state,
		enum parts_sprite_type type);
struct parts_cg *parts_get_cg(struct parts *parts, int state);
struct parts_text *parts_get_text(struct parts *parts, int state);
struct parts_animation *parts_get_animation(struct parts *parts, int state);
struct parts_numeral *parts_get_numeral(struct parts *parts, int state);
struct parts_gauge *parts_get_hgauge(struct parts *parts, int state);
struct parts_gauge *parts_get_vgauge(struct parts *parts, int state);
struct parts_construction_process *parts_get_construction_process(struct parts *parts, int state);
struct parts_flash *parts_get_flash(struct parts *parts, int state);
struct parts_flat *parts_get_flat(struct parts *parts, int state);
struct parts_movie *parts_get_movie(struct parts *parts, int state);
struct parts_3dlayer *parts_get_3dlayer(struct parts *parts, int state);
Rectangle parts_get_hitbox(struct parts *parts, enum parts_state state);
void parts_set_pos(struct parts *parts, Point pos);
void parts_set_global_pos(Point pos);
void parts_set_dims(struct parts *parts, struct parts_common *common, int w, int h);
void parts_set_scale_x(struct parts *parts, float mag);
void parts_set_scale_y(struct parts *parts, float mag);
void parts_set_rotation_z(struct parts *parts, float rot);
void parts_set_alpha(struct parts *parts, int alpha);
void parts_set_show(struct parts *parts, bool show);
void parts_set_multiply_color(struct parts *parts, SDL_Color color);
void parts_set_state(struct parts *parts, enum parts_state state);
void parts_set_parent(struct parts *parts, struct parts *parent);
bool parts_is_visible(struct parts *parts);
bool parts_is_visible_with(struct parts *parts, bool message_window_show);
void parts_release(int parts_no);
void parts_release_all(void);
void parts_scene_release(struct parts_scene *scene, int parts_no);
void parts_scene_release_all(struct parts_scene *scene);
void parts_set_surface_area(struct parts *parts, struct parts_common *common, int x, int y, int w, int h);
extern bool parts_message_window_show;

extern struct parts_numeral_font *parts_numeral_fonts;
extern int parts_nr_numeral_fonts;

// for save.c
void parts_list_resort(struct parts *parts);
void parts_component_dirty(struct parts *parts);
void parts_recalculate_hitbox(struct parts *parts);
void parts_sprite_reset(struct parts_sprite *sprite, enum parts_sprite_type type);
bool parts_cg_set(struct parts *parts, struct parts_cg *cg, struct string *cg_name);
bool parts_cg_set_by_index(struct parts *parts, struct parts_cg *cg, int cg_no);
void parts_text_append(struct parts *parts, struct parts_text *t, struct string *text);
bool parts_animation_set_cg_by_index(struct parts *parts, struct parts_animation *anim,
		int cg_no, int nr_frames, int frame_time);
bool parts_animation_set_cg(struct parts *parts, struct parts_animation *anim,
		struct string *cg_name, int start_no, int nr_frames, int frame_time);
void parts_numeral_font_init(struct parts_numeral_font *font);
bool parts_numeral_set_number(struct parts *parts, struct parts_numeral *num, int n);
bool parts_gauge_set_cg(struct parts *parts, struct parts_gauge *g, struct string *cg_name);
bool parts_gauge_set_cg_by_index(struct parts *parts, struct parts_gauge *g, int cg_no);
void parts_hgauge_set_rate(struct parts *parts, struct parts_gauge *g, float rate);
void parts_vgauge_set_rate(struct parts *parts, struct parts_gauge *g, float rate);
bool parts_3dlayer_create_plugin(struct parts_3dlayer *l);

// text.c
void parts_text_free(struct parts_text *t);
void parts_set_font_color(struct parts *parts, int r, int g, int b, int state);
struct string *parts_text_line_get(struct parts_text_line *line);
struct string *parts_text_get(struct parts_text *t);

// widget.c
void parts_utf2sjis_array(const char **strs, int n);
const char *parts_widget_look_suffix(int look);
struct string *parts_widget_resource_name(struct string *base, const char *infix,
		const char *suffix);
void parts_widget_free(struct parts *parts);
void parts_type_reset(struct parts *parts, enum parts_type type,
		enum parts_sprite_type sprite_type);
void parts_set_type(struct parts *parts, enum parts_type type);
void parts_widget_update(struct parts *parts);
void parts_widget_end_input(struct parts *parts);

// True for checkboxes also.
static inline bool parts_is_button(struct parts *parts)
{
	return parts->type == PARTS_TYPE_BUTTON
		|| parts->type == PARTS_TYPE_CHECKBOX;
}

static inline bool parts_is_scrollbar(struct parts *parts)
{
	return parts->type == PARTS_TYPE_VSCROLLBAR
		|| parts->type == PARTS_TYPE_HSCROLLBAR;
}

// button.c
enum parts_button_resource {
	PARTS_BUTTON_FLAT,
	PARTS_BUTTON_CG,
	PARTS_BUTTON_GENERATED,
};
void parts_button_style_init(struct parts_button_style *s, int w, int h);
void parts_button_style_free(struct parts_button_style *s);
enum parts_button_resource parts_button_style_load(struct parts *parts, int state,
		struct parts_button_style *s, const char *infix, int look);
void parts_button_style_draw_background(struct parts *parts, int state,
		struct parts_button_style *s, int look);
void parts_button_style_draw_label(Texture *t, struct parts_button_style *s, bool pressed);
void parts_button_style_measure_text(struct parts_button_style *s, int *width, int *height,
		int *line_height);
void parts_button_style_draw_text(Texture *t, struct parts_button_style *s, int x, int y,
		int line_height, bool blend);
struct parts_button *parts_get_button(struct parts *parts);
void parts_button_free(struct parts_button *b);
void parts_button_rebuild(struct parts *parts);

// checkbox.c
struct parts_checkbox *parts_get_checkbox(struct parts *parts);
void parts_checkbox_free(struct parts_checkbox *c);
void parts_checkbox_rebuild(struct parts *parts);
void parts_checkbox_set_checked(struct parts *parts, bool checked);
void parts_checkbox_click(struct parts *parts, Point pos);

// radiobox.c
struct parts_radiobox *parts_get_radiobox(struct parts *parts);
void parts_radiobox_free(struct parts_radiobox *box);
void parts_radiobox_member_changed(struct parts *member, bool checked);

// render.c
void parts_render_init(void);
void parts_render_update(void);
void parts_engine_dirty(void);
void parts_engine_clean(void);
void parts_dirty(struct parts *parts);
void parts_sp_render(struct sprite *sp);
void parts_render(struct parts *parts);
void parts_render_family(struct parts *parts);

// scrollbar.c
struct parts_scrollbar *parts_get_scrollbar(struct parts *parts, bool horizontal);
void parts_scrollbar_free(struct parts_scrollbar *s);
void parts_scrollbar_rebuild(struct parts *parts);
void parts_scrollbar_update(struct parts *parts);
void parts_scrollbar_mouse(struct parts *parts, Point pos, bool down,
		bool trigger, bool hovered, int passed_time);
void parts_scrollbar_reset_input(struct parts *parts);

// motion.c
void parts_clear_motion(struct parts *parts);
void parts_add_motion(struct parts *parts, struct parts_motion *motion);

// input.c
extern bool parts_began_click;
void parts_input_reset_drag(struct parts *parts);

// message.c
enum parts_message_type {
	PARTS_MSG_MOUSE_ENTER    = 1,
	PARTS_MSG_MOUSE_MOVE     = 2,
	PARTS_MSG_MOUSE_LEAVE    = 3,
	PARTS_MSG_MOUSE_WHEEL    = 4,
	PARTS_MSG_MOUSE_CLICK    = 5,
	PARTS_MSG_MOUSE_ON       = 6,
	PARTS_MSG_DRAG_BEGIN     = 7,
	PARTS_MSG_DRAGGING       = 8,
	PARTS_MSG_DRAG_END       = 9,
	PARTS_MSG_DROP_ENTER     = 10,
	PARTS_MSG_DROP_ON        = 11,
	PARTS_MSG_DROPPED        = 12,
	PARTS_MSG_DROP_LEAVE     = 13,
	PARTS_MSG_KEY_TRIGGER    = 14,
	PARTS_MSG_KEY_DOWN       = 15,
	PARTS_MSG_KEY_PRESS      = 16,
	PARTS_MSG_KEY_UP         = 17,
	PARTS_MSG_SCROLL         = 20,
	PARTS_MSG_CHANGED        = 22,
};

void parts_msg_push(struct parts* parts, int type, const char *fmt, ...);

// construction.c
void parts_cp_op_free(struct parts_cp_op *op);
void parts_add_cp_op(struct parts_construction_process *cproc, struct parts_cp_op *op);
bool parts_build_construction_process(struct parts *parts,
		struct parts_construction_process *cproc);
bool parts_clear_construction_process(struct parts_construction_process *cproc);

// flash.c
void parts_flash_free(struct parts_flash *f);
bool parts_flash_load(struct parts *parts, struct parts_flash *f, struct string *filename);
bool parts_flash_update(struct parts_flash *f, int passed_time);
bool parts_flash_seek(struct parts_flash *f, int frame);

// flat.c
void parts_flat_free(struct parts_flat *f);
bool parts_flat_load(struct parts *parts, struct parts_flat *f, struct string *filename);
bool parts_flat_change_cg(struct parts_flat *f, struct string *old_name, struct string *new_name);
bool parts_flat_update(struct parts_flat *f, int passed_time);
int parts_flat_find_library(struct flat *fl, const char *name);
int parts_flat_stop_motion_get_cg_lib(struct parts_flat *f, int sm_lib_idx, int local);

struct flat_emitter;
struct flat_key_data_graphic;

struct flat_emitter_particle {
	vec2 pos;          // emitter-space position (pixels)
	vec2 scale;
	vec3 rot;          // degrees (x, y, z)
	float fade_alpha;  // 0-1.0
	int cg_lib_idx;    // CG library index of the texture for this particle
};

// Per-key emitter properties after applying the emitter's inherit_* flags.
struct flat_emitter_layer_effective {
	vec2 pos;
	bool reverse_lr, reverse_tb;
	float alpha;
	vec3 add_color;
	vec3 mul_color;
	int draw_filter;
	bool use_scale;
	bool use_rotation;
	bool use_origin;
};

#define FLAT_MAX_ANCESTOR_DEPTH 32
struct flat_key_stack {
	const struct flat_key_data_graphic *keys[FLAT_MAX_ANCESTOR_DEPTH];
	int count;
};

typedef void (*flat_emitter_particle_fn)(const struct flat_emitter_particle *p,
		void *ud);
void parts_flat_align_offset(int align, int w, int h, vec2 out);
bool parts_flat_emitter_get_align_offset(struct parts_flat *f, int emitter_lib_idx, vec2 out);
void parts_flat_foreach_emitter_particle(struct parts_flat *f, int emitter_lib_idx,
		const struct flat_key_data_graphic *keys,
		int birth_frame, int age, int frame_count,
		flat_emitter_particle_fn fn, void *ud);
void parts_flat_build_layer_matrix(const struct flat_key_data_graphic *key,
		vec2 pos,
		bool use_rotation, bool use_scale, bool use_origin,
		bool reverse_lr, bool reverse_tb,
		mat4 out);
void parts_flat_build_emitter_base_matrix(const struct flat_emitter *em,
		const struct flat_key_stack *stack, mat4 out);
void parts_flat_emitter_merge_key(const struct flat_emitter *em,
		const struct flat_key_data_graphic *birth,
		const struct flat_key_data_graphic *cur,
		struct flat_key_data_graphic *out);
void parts_flat_emitter_resolve_layer(
		const struct flat_emitter *em,
		const struct flat_key_data_graphic *key,
		float parts_alpha, float layer_alpha,
		struct flat_emitter_layer_effective *out);

// layoutbox.c
struct parts_layoutbox *parts_get_layoutbox(struct parts *parts);
void parts_do_layout(struct parts *parts);

// debug.c
struct sprite;
void parts_debug_init(void);
cJSON *parts_engine_to_json(struct sprite *sp, bool verbose);
cJSON *parts_sp_to_json(struct sprite *sp, bool verbose);

static inline bool parts_state_valid(int state)
{
	return state >= 0 && state <= 2;
}

enum parts_align {
	PARTS_ALIGN_TOP_LEFT = 1,
	PARTS_ALIGN_TOP_CENTER,
	PARTS_ALIGN_TOP_RIGHT,
	PARTS_ALIGN_MIDDLE_LEFT,
	PARTS_ALIGN_CENTER,
	PARTS_ALIGN_MIDDLE_RIGHT,
	PARTS_ALIGN_BOTTOM_LEFT,
	PARTS_ALIGN_BOTTOM_CENTER,
	PARTS_ALIGN_BOTTOM_RIGHT,
};

static inline bool parts_align_valid(int mode)
{
	return mode >= PARTS_ALIGN_TOP_LEFT && mode <= PARTS_ALIGN_BOTTOM_RIGHT;
}

static inline int parts_align_part(int index, int len)
{
	return index == 0 ? 0 : index == 1 ? len / 2 : len;
}

static inline int parts_align_x(int mode, int len)
{
	return parts_align_valid(mode) ? parts_align_part((mode - 1) % 3, len) : 0;
}

static inline int parts_align_y(int mode, int len)
{
	return parts_align_valid(mode) ? parts_align_part((mode - 1) / 3, len) : 0;
}

#endif /* SYSTEM4_PARTS_INTERNAL_H */
