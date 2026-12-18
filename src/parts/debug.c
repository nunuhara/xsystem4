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

#include <math.h>

#include "system4.h"
#include "system4/cg.h"
#include "system4/string.h"
#include "system4/utfsjis.h"

#include "xsystem4.h"
#include "cJSON.h"
#include "json.h"
#include "parts_internal.h"

static void cJSON_AddSjisToObject(cJSON *obj, const char *name, const char *sjis)
{
	// TODO: can avoid copy by implementing this as part of cJSON proper
	char *utf = sjis2utf(sjis, 0);
	cJSON_AddStringToObject(obj, name, utf);
	free(utf);
}

static void parts_cg_to_json(struct parts_cg *cg, cJSON *out, bool verbose)
{
	cJSON_AddNumberToObject(out, "no", cg->no);
}

static void parts_text_to_json(struct parts_text *text, cJSON *out, bool verbose)
{
	cJSON *lines;

	cJSON_AddItemToObjectCS(out, "lines", lines = cJSON_CreateArray());
	for (unsigned i = 0; i < text->nr_lines; i++) {
		cJSON *line;
		struct string *s = parts_text_line_get(&text->lines[i]);
		cJSON_AddItemToArray(lines, line = cJSON_CreateObject());
		cJSON_AddSjisToObject(line, "contents", s->text);
		cJSON_AddNumberToObject(line, "width", text->lines[i].width);
		cJSON_AddNumberToObject(line, "height", text->lines[i].height);
		free_string(s);
	}
	cJSON_AddNumberToObject(out, "line_space", text->line_space);
	Point cursor = { lroundf(text->cursor.x), text->cursor.y };
	cJSON_AddItemToObjectCS(out, "cursor", point_to_json(&cursor, verbose));
	cJSON_AddItemToObjectCS(out, "text_style", text_style_to_json(&text->ts, verbose));
	cJSON_AddBoolToObject(out, "use_float_coordinates", text->use_float_coordinates);
}

static void parts_animation_to_json(struct parts_animation *anim, cJSON *out, bool verbose)
{
	cJSON *frames;

	cJSON_AddNumberToObject(out, "start_no", anim->start_no);
	cJSON_AddNumberToObject(out, "frame_time", anim->frame_time);
	cJSON_AddNumberToObject(out, "elapsed", anim->elapsed);
	cJSON_AddNumberToObject(out, "current_frame", anim->current_frame);
	cJSON_AddItemToObjectCS(out, "frames", frames = cJSON_CreateArray());
	for (unsigned i = 0; i < anim->nr_frames; i++) {
		cJSON_AddItemToArray(frames, texture_to_json(&anim->frames[i], verbose));
	}
}

static void parts_numeral_to_json(struct parts_numeral *num, cJSON *out, bool verbose)
{
	cJSON *cg;

	cJSON_AddBoolToObject(out, "have_num", num->have_num);
	cJSON_AddNumberToObject(out, "num", num->num);
	cJSON_AddNumberToObject(out, "space", num->space);
	cJSON_AddBoolToObject(out, "show_comma", num->show_comma);
	cJSON_AddNumberToObject(out, "length", num->length);
	if (num->font_no >= 0) {
		struct parts_numeral_font *font = &parts_numeral_fonts[num->font_no];
		cJSON_AddNumberToObject(out, "cg_no", font->cg_no);
		cJSON_AddItemToObjectCS(out, "cg", cg = cJSON_CreateArray());
		for (int i = 0; i < 12; i++) {
			cJSON_AddItemToArray(cg, texture_to_json(&font->cg[i], verbose));
		}
	} else {
		cJSON_AddNumberToObject(out, "cg_no", -1);
		cJSON_AddItemToObjectCS(out, "cg", cg = cJSON_CreateArray());
	}
}

static void parts_gauge_to_json(struct parts_gauge *gauge, cJSON *out, bool verbose)
{
	cJSON_AddItemToObject(out, "cg", texture_to_json(&gauge->cg, verbose));
}

static void parts_construction_process_to_json(struct parts_construction_process *cproc,
		cJSON *out, bool verbose)
{
	static const char *type_names[PARTS_NR_CP_TYPES] = {
		[PARTS_CP_CREATE] = "create",
		[PARTS_CP_CREATE_PIXEL_ONLY] = "create_pixel_only",
		[PARTS_CP_CG] = "cg",
		[PARTS_CP_FILL] = "fill",
		[PARTS_CP_FILL_ALPHA_COLOR] = "fill_alpha_color",
		[PARTS_CP_FILL_AMAP] = "fill_amap",
		[PARTS_CP_FILL_WITH_ALPHA] = "fill_with_alpha",
		[PARTS_CP_DRAW_RECT] = "draw_rect",
		[PARTS_CP_DRAW_CUT_CG] = "draw_cut_cg",
		[PARTS_CP_COPY_CUT_CG] = "copy_cut_cg",
		[PARTS_CP_DRAW_TEXT] = "draw_text",
		[PARTS_CP_COPY_TEXT] = "copy_text",
		[PARTS_CP_GRAY_FILTER] = "gray_filter",
		[PARTS_CP_DRAW_LINE] = "draw_line",
	};

	cJSON *ops, *tmp;

	cJSON_AddItemToObjectCS(out, "operations", ops = cJSON_CreateArray());

	struct parts_cp_op *op;
	TAILQ_FOREACH(op, &cproc->ops, entry) {
		const char *type = "invalid";
		if (op->type >= 0 && op->type < PARTS_NR_CP_TYPES)
			type = type_names[op->type];

		cJSON *obj;
		cJSON_AddItemToArray(ops, obj = cJSON_CreateObject());
		cJSON_AddStringToObject(obj, "type", type);
		switch (op->type) {
		case PARTS_CP_CREATE:
		case PARTS_CP_CREATE_PIXEL_ONLY:
			cJSON_AddItemToObjectCS(obj, "size", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "w", op->create.w);
			cJSON_AddNumberToObject(tmp, "h", op->create.h);
			break;
		case PARTS_CP_CG:
			cJSON_AddSjisToObject(obj, "name", op->cg.name->text);
			break;
		case PARTS_CP_FILL:
		case PARTS_CP_FILL_ALPHA_COLOR:
		case PARTS_CP_FILL_AMAP:
		case PARTS_CP_FILL_WITH_ALPHA:
		case PARTS_CP_DRAW_RECT:
			cJSON_AddItemToObjectCS(obj, "rect", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "x", op->fill.x);
			cJSON_AddNumberToObject(tmp, "y", op->fill.y);
			cJSON_AddNumberToObject(tmp, "w", op->fill.w);
			cJSON_AddNumberToObject(tmp, "h", op->fill.h);
			cJSON_AddItemToObjectCS(obj, "color", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "r", op->fill.r);
			cJSON_AddNumberToObject(tmp, "g", op->fill.g);
			cJSON_AddNumberToObject(tmp, "b", op->fill.b);
			cJSON_AddNumberToObject(tmp, "a", op->fill.a);
			break;
		case PARTS_CP_DRAW_LINE:
			cJSON_AddItemToObjectCS(obj, "p1", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "x", op->line.x1);
			cJSON_AddNumberToObject(tmp, "y", op->line.y1);
			cJSON_AddItemToObjectCS(obj, "p2", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "x", op->line.x2);
			cJSON_AddNumberToObject(tmp, "y", op->line.y2);
			cJSON_AddItemToObjectCS(obj, "color", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "r", op->line.r);
			cJSON_AddNumberToObject(tmp, "g", op->line.g);
			cJSON_AddNumberToObject(tmp, "b", op->line.b);
			cJSON_AddNumberToObject(tmp, "a", op->line.a);
			break;
		case PARTS_CP_DRAW_CUT_CG:
		case PARTS_CP_COPY_CUT_CG:
			cJSON_AddSjisToObject(obj, "name", op->cut_cg.cg_name->text);
			cJSON_AddItemToObjectCS(obj, "dst", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "x", op->cut_cg.dx);
			cJSON_AddNumberToObject(tmp, "y", op->cut_cg.dy);
			cJSON_AddNumberToObject(tmp, "w", op->cut_cg.dw);
			cJSON_AddNumberToObject(tmp, "h", op->cut_cg.dh);
			cJSON_AddItemToObjectCS(obj, "src", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "x", op->cut_cg.sx);
			cJSON_AddNumberToObject(tmp, "y", op->cut_cg.sy);
			cJSON_AddNumberToObject(tmp, "w", op->cut_cg.sw);
			cJSON_AddNumberToObject(tmp, "h", op->cut_cg.sh);
			cJSON_AddNumberToObject(obj, "interp_type", op->cut_cg.interp_type);
			break;
		case PARTS_CP_DRAW_TEXT:
		case PARTS_CP_COPY_TEXT:
			cJSON_AddSjisToObject(obj, "text", op->text.text->text);
			cJSON_AddItemToObjectCS(obj, "pos", tmp = cJSON_CreateObject());
			cJSON_AddNumberToObject(tmp, "x", op->text.x);
			cJSON_AddNumberToObject(tmp, "y", op->text.y);
			cJSON_AddNumberToObject(obj, "line_space", op->text.line_space);
			cJSON_AddItemToObjectCS(obj, "style", text_style_to_json(&op->text.style, verbose));
			break;
		case PARTS_CP_GRAY_FILTER:
			cJSON_AddNumberToObject(obj, "x", op->filter.x);
			cJSON_AddNumberToObject(obj, "y", op->filter.y);
			cJSON_AddNumberToObject(obj, "w", op->filter.w);
			cJSON_AddNumberToObject(obj, "h", op->filter.h);
			cJSON_AddBoolToObject(obj, "full_size", op->filter.full_size);
			break;
		}
	}
}

static void parts_flash_to_json(struct parts_flash *flash, cJSON *out, bool verbose)
{
	cJSON_AddSjisToObject(out, "filename", flash->name->text);
	cJSON_AddNumberToObject(out, "frame_count", flash->swf->frame_count);
	cJSON_AddNumberToObject(out, "current_frame", flash->current_frame);
}

static void parts_flat_to_json(struct parts_flat *flat, cJSON *out, bool verbose)
{
	if (flat->name)
		cJSON_AddSjisToObject(out, "name", flat->name->text);
	if (flat->root_state)
		cJSON_AddNumberToObject(out, "current_frame", flat->root_state->current_frame);
	cJSON_AddNumberToObject(out, "end_frame", flat->end_frame);
}

static void parts_movie_to_json(struct parts_movie *movie, cJSON *out, bool verbose)
{
	cJSON_AddNumberToObject(out, "sprite_no", movie->sprite_no);
}

static cJSON *parts_sprite_to_json(struct parts_sprite *sprite, bool verbose)
{
	static const char *sprite_types[PARTS_NR_SPRITE_TYPES] = {
		[PARTS_SPRITE_NONE] = "uninitialized",
		[PARTS_SPRITE_CG] = "cg",
		[PARTS_SPRITE_TEXT] = "text",
		[PARTS_SPRITE_ANIMATION] = "animation",
		[PARTS_SPRITE_NUMERAL] = "numeral",
		[PARTS_SPRITE_HGAUGE] = "hgauge",
		[PARTS_SPRITE_VGAUGE] = "vgauge",
		[PARTS_SPRITE_CONSTRUCTION_PROCESS] = "construction_process",
		[PARTS_SPRITE_FLASH] = "flash",
		[PARTS_SPRITE_FLAT] = "flat"
	};
	const char *type = "invalid";
	if (sprite->type >= 0 && sprite->type < PARTS_NR_SPRITE_TYPES)
		type = sprite_types[sprite->type];

	cJSON *obj = cJSON_CreateObject();
	cJSON_AddStringToObject(obj, "type", type);
	cJSON_AddItemToObjectCS(obj, "size", wh_to_json(sprite->common.w, sprite->common.h, verbose));
	cJSON_AddItemToObjectCS(obj, "origin_offset", point_to_json(&sprite->common.origin_offset, verbose));
	cJSON_AddItemToObjectCS(obj, "hitbox", rectangle_to_json(&sprite->common.hitbox, verbose));
	cJSON_AddItemToObjectCS(obj, "surface_area", rectangle_to_json(&sprite->common.surface_area, verbose));

	switch (sprite->type) {
	case PARTS_SPRITE_NONE:
		break;
	case PARTS_SPRITE_CG:
		parts_cg_to_json(&sprite->cg, obj, verbose);
		break;
	case PARTS_SPRITE_TEXT:
		parts_text_to_json(&sprite->text, obj, verbose);
		break;
	case PARTS_SPRITE_ANIMATION:
		parts_animation_to_json(&sprite->anim, obj, verbose);
		break;
	case PARTS_SPRITE_NUMERAL:
		parts_numeral_to_json(&sprite->num, obj, verbose);
		break;
	case PARTS_SPRITE_HGAUGE:
	case PARTS_SPRITE_VGAUGE:
		parts_gauge_to_json(&sprite->gauge, obj, verbose);
		break;
	case PARTS_SPRITE_CONSTRUCTION_PROCESS:
		parts_construction_process_to_json(&sprite->cproc, obj, verbose);
		break;
	case PARTS_SPRITE_FLASH:
		parts_flash_to_json(&sprite->flash, obj, verbose);
		break;
	case PARTS_SPRITE_FLAT:
		parts_flat_to_json(&sprite->flat, obj, verbose);
		break;
	case PARTS_SPRITE_MOVIE:
		parts_movie_to_json(&sprite->movie, obj, verbose);
		break;
	case PARTS_SPRITE_RECT_DETECTION:
		break;
	case PARTS_SPRITE_3DLAYER:
		cJSON_AddNumberToObject(obj, "plugin", sprite->layer3d.plugin);
		cJSON_AddNumberToObject(obj, "sprite_no", sprite->layer3d.sprite_no);
		break;
	}

	return obj;
}

static cJSON *parts_params_to_json(struct parts_params *params, bool verbose)
{
	cJSON *obj, *tmp;

	obj = cJSON_CreateObject();
	cJSON_AddNumberToObject(obj, "z", params->z);
	cJSON_AddItemToObjectCS(obj, "pos", point_to_json(&params->pos, verbose));
	cJSON_AddBoolToObject(obj, "show", params->show);
	cJSON_AddNumberToObject(obj, "alpha", params->alpha);
	cJSON_AddItemToObjectCS(obj, "scale", tmp = cJSON_CreateObject());
	cJSON_AddNumberToObject(tmp, "x", params->scale.x);
	cJSON_AddNumberToObject(tmp, "y", params->scale.y);
	cJSON_AddItemToObjectCS(obj, "rotation", tmp = cJSON_CreateObject());
	cJSON_AddNumberToObject(tmp, "x", params->rotation.x);
	cJSON_AddNumberToObject(tmp, "y", params->rotation.y);
	cJSON_AddNumberToObject(tmp, "z", params->rotation.z);
	cJSON_AddItemToObjectCS(obj, "add_color", color_to_json(&params->add_color, verbose));
	cJSON_AddItemToObjectCS(obj, "mul_color", color_to_json(&params->multiply_color, verbose));
	cJSON_AddNumberToObject(obj, "alpha_clipper_parts_no", params->alpha_clipper_parts_no);
	return obj;
}

static cJSON *parts_motion_param_to_json(union parts_motion_param param, enum parts_motion_type type)
{
	cJSON *obj;

	switch (type) {
	case PARTS_MOTION_POS:
		obj = cJSON_CreateObject();
		cJSON_AddNumberToObject(obj, "x", param.x);
		cJSON_AddNumberToObject(obj, "y", param.y);
		return obj;
	case PARTS_MOTION_VIBRATION_SIZE:
		obj = cJSON_CreateObject();
		cJSON_AddNumberToObject(obj, "w", param.x);
		cJSON_AddNumberToObject(obj, "h", param.y);
		return obj;
	case PARTS_MOTION_ALPHA:
	case PARTS_MOTION_CG:
	case PARTS_MOTION_NUMERAL_NUMBER:
		return cJSON_CreateNumber(param.i);
	case PARTS_MOTION_HGAUGE_RATE:
	case PARTS_MOTION_VGAUGE_RATE:
	case PARTS_MOTION_MAG_X:
	case PARTS_MOTION_MAG_Y:
	case PARTS_MOTION_ROTATE_X:
	case PARTS_MOTION_ROTATE_Y:
	case PARTS_MOTION_ROTATE_Z:
		return cJSON_CreateNumber(param.f);
	}
	return cJSON_CreateNull();
}

static cJSON *parts_motion_to_json(struct parts_motion *motion)
{
	static const char *type_names[PARTS_NR_MOTION_TYPES] = {
		[PARTS_MOTION_POS] = "pos",
		[PARTS_MOTION_ALPHA] = "alpha",
		[PARTS_MOTION_CG] = "cg",
		[PARTS_MOTION_HGAUGE_RATE] = "hgauge_rate",
		[PARTS_MOTION_VGAUGE_RATE] = "vgauge_rate",
		[PARTS_MOTION_NUMERAL_NUMBER] = "numeral_number",
		[PARTS_MOTION_MAG_X] = "mag_x",
		[PARTS_MOTION_MAG_Y] = "mag_y",
		[PARTS_MOTION_ROTATE_X] = "rotate_x",
		[PARTS_MOTION_ROTATE_Y] = "rotate_y",
		[PARTS_MOTION_ROTATE_Z] = "rotate_z",
		[PARTS_MOTION_VIBRATION_SIZE] = "vibration_size"
	};

	const char *type = "invalid";
	if (motion->type >= 0 && motion->type < PARTS_NR_MOTION_TYPES)
		type = type_names[motion->type];

	cJSON *obj;

	obj = cJSON_CreateObject();
	cJSON_AddStringToObject(obj, "type", type);
	cJSON_AddItemToObjectCS(obj, "begin", parts_motion_param_to_json(motion->begin, motion->type));
	cJSON_AddItemToObjectCS(obj, "end", parts_motion_param_to_json(motion->end, motion->type));
	cJSON_AddNumberToObject(obj, "begin_time", motion->begin_time);
	cJSON_AddNumberToObject(obj, "end_time", motion->end_time);
	return obj;
}

static cJSON *parts_scrollbar_to_json(struct parts_scrollbar *s, bool verbose)
{
	cJSON *obj = cJSON_CreateObject();
	if (s->horizontal) {
		cJSON_AddItemToObjectCS(obj, "size", wh_to_json(s->length, s->thickness, verbose));
		cJSON_AddNumberToObject(obj, "left_width", s->leading);
		cJSON_AddNumberToObject(obj, "right_width", s->trailing);
	} else {
		cJSON_AddItemToObjectCS(obj, "size", wh_to_json(s->thickness, s->length, verbose));
		cJSON_AddNumberToObject(obj, "up_height", s->leading);
		cJSON_AddNumberToObject(obj, "down_height", s->trailing);
	}
	cJSON_AddNumberToObject(obj, "total_size", s->total_size);
	cJSON_AddNumberToObject(obj, "view_size", s->view_size);
	cJSON_AddNumberToObject(obj, "scroll_pos", s->pos);
	cJSON_AddNumberToObject(obj, "scroll_rate", s->rate);
	cJSON_AddNumberToObject(obj, "move_size_by_button", s->move_size);
	cJSON_AddSjisToObject(obj, "cg_name", s->cg_name->text);
	cJSON_AddNumberToObject(obj, "thumb_length", s->thumb_length);
	return obj;
}

cJSON *parts_to_json(struct parts *parts, bool recursive, bool verbose)
{
	static const char *state_names[PARTS_NR_STATES] = {
		[PARTS_STATE_DEFAULT] = "default",
		[PARTS_STATE_HOVERED] = "hovered",
		[PARTS_STATE_CLICKED] = "clicked"
	};
	const char *state = "invalid";
	if (parts->state >= 0 && parts->state < PARTS_NR_STATES)
		state = state_names[parts->state];

	cJSON *obj, *motions, *children;

	obj = cJSON_CreateObject();
	cJSON_AddNumberToObject(obj, "no", parts->no);
	cJSON_AddStringToObject(obj, "state", state);
	cJSON_AddItemToObjectCS(obj, "default", parts_sprite_to_json(&parts->sprites[PARTS_STATE_DEFAULT], verbose));
	cJSON_AddItemToObjectCS(obj, "hovered", parts_sprite_to_json(&parts->sprites[PARTS_STATE_HOVERED], verbose));
	cJSON_AddItemToObjectCS(obj, "clicked", parts_sprite_to_json(&parts->sprites[PARTS_STATE_CLICKED], verbose));
	cJSON_AddItemToObjectCS(obj, "local", parts_params_to_json(&parts->local, verbose));
	cJSON_AddItemToObjectCS(obj, "global", parts_params_to_json(&parts->global, verbose));
	if (parts_multi_controller)
		cJSON_AddNumberToObject(obj, "controller", parts->controller_no);
	if (parts->delegate_index >= 0)
		cJSON_AddNumberToObject(obj, "delegate_index", parts->delegate_index);
	cJSON_AddNumberToObject(obj, "sprite_deform", parts->sprite_deform);
	cJSON_AddBoolToObject(obj, "clickable", parts->clickable);
	cJSON_AddBoolToObject(obj, "pass_cursor", parts->pass_cursor);
	cJSON_AddBoolToObject(obj, "lock_input_state", parts->lock_input_state);
	cJSON_AddBoolToObject(obj, "want_save", parts->want_save);
	if (parts->on_cursor_sound >= 0)
		cJSON_AddNumberToObject(obj, "on_cursor_sound", parts->on_cursor_sound);
	if (parts->on_click_sound >= 0)
		cJSON_AddNumberToObject(obj, "on_click_sound", parts->on_click_sound);
	bool has_sound_name = false;
	for (int i = 0; i < PARTS_NR_STATES; i++)
		has_sound_name |= parts->sound_names[i] != NULL;
	if (has_sound_name) {
		cJSON *sound_names;
		cJSON_AddItemToObjectCS(obj, "sound_names", sound_names = cJSON_CreateArray());
		for (int i = 0; i < PARTS_NR_STATES; i++) {
			struct string *name = parts->sound_names[i];
			char *utf = sjis2utf(name ? name->text : "", 0);
			cJSON_AddItemToArray(sound_names, cJSON_CreateString(utf));
			free(utf);
		}
	}
	cJSON_AddNumberToObject(obj, "origin_mode", parts->origin_mode);
	cJSON_AddNumberToObject(obj, "parent", parts->parent ? parts->parent->no : -1);
	if (parts->linked_to >= 0)
		cJSON_AddNumberToObject(obj, "linked_to", parts->linked_to);
	if (parts->linked_from >= 0)
		cJSON_AddNumberToObject(obj, "linked_from", parts->linked_from);
	cJSON_AddNumberToObject(obj, "draw_filter", parts->draw_filter);
	cJSON_AddBoolToObject(obj, "message_window", parts->message_window);
	if (parts_is_scrollbar(parts))
		cJSON_AddItemToObjectCS(obj, parts->widget.scrollbar->horizontal ? "hscrollbar" : "vscrollbar",
				parts_scrollbar_to_json(parts->widget.scrollbar, verbose));
	if (parts->type == PARTS_TYPE_LAYOUTBOX) {
		cJSON *lb = cJSON_CreateObject();
		cJSON_AddNumberToObject(lb, "layout_type", parts->widget.layoutbox->layout_type);
		cJSON_AddNumberToObject(lb, "align", parts->widget.layoutbox->align);
		cJSON_AddItemToObjectCS(obj, "layoutbox", lb);
	}

	cJSON_AddItemToObjectCS(obj, "motions", motions = cJSON_CreateArray());
	struct parts_motion *motion;
	TAILQ_FOREACH(motion, &parts->motion, entry) {
		cJSON_AddItemToArray(motions, parts_motion_to_json(motion));
	}

	if (!recursive)
		return obj;

	cJSON_AddItemToObjectCS(obj, "children", children = cJSON_CreateArray());
	struct parts *child;
	PARTS_FOREACH_CHILD(child, parts) {
		cJSON_AddItemToArray(children, parts_to_json(child, true, verbose));
	}

	return obj;
}

cJSON *parts_sp_to_json(struct sprite *sp, bool verbose)
{
	cJSON *ent = scene_sprite_to_json(sp, verbose);
	cJSON_AddItemToObjectCS(ent, "parts", parts_to_json((struct parts*)sp, false, verbose));
	return ent;
}

cJSON *parts_engine_to_json(struct sprite *sp, bool verbose)
{
	// XXX: only add parts to sprite object in verbose mode
	cJSON *obj = scene_sprite_to_json(sp, verbose);
	if (!verbose)
		return obj;

	cJSON *a;
	cJSON_AddItemToObjectCS(obj, "parts", a = cJSON_CreateArray());

	struct parts *parts;
	PARTS_LIST_FOREACH(parts) {
		if (!parts->parent)
			cJSON_AddItemToArray(a, parts_to_json(parts, true, verbose));
	}
	return obj;
}

#ifdef DEBUGGER_ENABLED

#include "debugger.h"

static struct parts *dbg_get_parts(const char *no)
{
	struct parts *parts = parts_try_get(atoi(no));
	if (!parts)
		DBG_ERROR("No parts object with ID '%s'", no);
	return parts;
}

static void parts_cmd_parts(unsigned nr_args, char **args)
{
	struct parts *parts = dbg_get_parts(args[0]);
	if (!parts)
		return;

	cJSON *json = parts_to_json(parts, true, true);
	char *text = cJSON_Print(json);

	sys_message("%s\n", text);

	free(text);
	cJSON_Delete(json);
}

static void parts_list_print(struct parts *parts, int indent)
{
	indent_message(indent, parts->local.show ? "+ " : "- ");
	sys_message("parts %d ", parts->no);
	struct parts_sprite *sprite = &parts->sprites[parts->state];
	if (parts_is_scrollbar(parts)) {
		struct parts_scrollbar *s = parts->widget.scrollbar;
		sys_message("(%cscrollbar pos=%d/%d)", s->horizontal ? 'h' : 'v', s->pos, s->total_size);
	} else if (parts->type == PARTS_TYPE_LAYOUTBOX) {
		sys_message("(layoutbox type=%d)", parts->widget.layoutbox->layout_type);
	} else switch (sprite->type) {
	case PARTS_SPRITE_NONE:
		sys_message("(uninitialized)");
		break;
	case PARTS_SPRITE_CG:
		if (sprite->cg.name)
			sys_message("(cg %s)", display_sjis0(sprite->cg.name->text));
		else
			sys_message("(cg %d)", sprite->cg.no);
		break;
	case PARTS_SPRITE_TEXT: {
		struct string *str = parts_text_get(&sprite->text);
		sys_message("(text %s)", display_sjis0(str->text));
		free_string(str);
		break;
	}
	case PARTS_SPRITE_ANIMATION:
		sys_message("(animation %d+%d)", sprite->anim.start_no, sprite->anim.nr_frames);
		break;
	case PARTS_SPRITE_NUMERAL:
		sys_message("(numeral %d)", sprite->num.font_no);
		break;
	case PARTS_SPRITE_HGAUGE:
		sys_message("(hgauge)"); // TODO? store rate and cg and print them here
		break;
	case PARTS_SPRITE_VGAUGE:
		sys_message("(vgauge)");
		break;
	case PARTS_SPRITE_CONSTRUCTION_PROCESS: {
		sys_message("(construction process:");
		struct parts_cp_op *op;
		TAILQ_FOREACH(op, &sprite->cproc.ops, entry) {
			switch (op->type) {
			case PARTS_CP_CREATE:
				sys_message(" create");
				break;
			case PARTS_CP_CREATE_PIXEL_ONLY:
				sys_message(" create-pixel-only");
				break;
			case PARTS_CP_CG:
				sys_message(" cg");
				break;
			case PARTS_CP_FILL:
				sys_message(" fill");
				break;
			case PARTS_CP_FILL_ALPHA_COLOR:
				sys_message(" fill-alpha-color");
				break;
			case PARTS_CP_FILL_AMAP:
				sys_message(" fill-amap");
				break;
			case PARTS_CP_FILL_WITH_ALPHA:
				sys_message(" fill-with-alpha");
				break;
			case PARTS_CP_DRAW_RECT:
				sys_message(" draw-rect");
				break;
			case PARTS_CP_DRAW_CUT_CG:
				sys_message(" draw-cut-cg");
				break;
			case PARTS_CP_COPY_CUT_CG:
				sys_message(" copy-cut-cg");
				break;
			case PARTS_CP_DRAW_TEXT:
				sys_message(" draw-text");
				break;
			case PARTS_CP_COPY_TEXT:
				sys_message(" copy-text");
				break;
			case PARTS_CP_GRAY_FILTER:
				sys_message(" gray-filter");
				break;
			case PARTS_CP_DRAW_LINE:
				sys_message(" draw-line");
				break;
			}
		}
		sys_message(")");
		break;
	}
	case PARTS_SPRITE_FLASH:
		sys_message("(flash %s)", display_sjis0(sprite->flash.name->text));
		break;
	case PARTS_SPRITE_FLAT:
		sys_message("(flat %s)", sprite->flat.name ? display_sjis0(sprite->flat.name->text) : "(null)");
		break;
	case PARTS_SPRITE_MOVIE:
		sys_message("(movie sp=%d)", sprite->movie.sprite_no);
		break;
	case PARTS_SPRITE_RECT_DETECTION:
		sys_message("(rect_detection)");
		break;
	case PARTS_SPRITE_3DLAYER:
		sys_message("(3dlayer plugin=%d sp=%d)", sprite->layer3d.plugin, sprite->layer3d.sprite_no);
		break;
	}

	sys_message(" @ controller=%d z=%d (%d)\n", parts->controller_no, parts->global.z, parts->local.z);

	struct parts *child;
	PARTS_FOREACH_CHILD(child, parts) {
		parts_list_print(child, indent + 1);
	}
}

static void parts_cmd_parts_list(unsigned nr_args, char **args)
{
	struct parts *parts;
	PARTS_LIST_FOREACH(parts) {
		if (!parts->parent)
			parts_list_print(parts, 0);
	}
}

static void parts_cmd_parts_save(unsigned nr_args, char **args)
{
	struct parts *parts = dbg_get_parts(args[0]);
	if (!parts)
		return;

	if (!parts->sprites[parts->state].common.texture.handle) {
		DBG_ERROR("parts texture not initialized");
		return;
	}

	// TODO: infer format from extension
	gfx_save_texture(&parts->sprites[parts->state].common.texture, args[1], ALCG_PNG);
}

static void parts_cmd_parts_render(unsigned nr_args, char **args)
{
	struct parts *parts = dbg_get_parts(args[0]);
	if (!parts)
		return;

	if (!parts->sprites[parts->state].common.texture.handle) {
		DBG_ERROR("parts texture not initialized");
		return;
	}

	// create output texture
	Texture t;
	gfx_init_texture_rgba(&t, config.view_width, config.view_height, (SDL_Color){0,0,0,0});

	// render parts to texture
	GLuint fbo = gfx_set_framebuffer(GL_DRAW_FRAMEBUFFER, &t, 0, 0, t.w, t.h);
	parts_render(parts);
	gfx_reset_framebuffer(GL_DRAW_FRAMEBUFFER, fbo);

	// write texture to disk
	// TODO: infer format from extension
	gfx_save_texture(&t, args[1], ALCG_PNG);
	gfx_delete_texture(&t);
}

void parts_debug_init(void)
{
	struct dbg_cmd cmds[] = {
		{ "show", NULL, "<parts-no>", "Display parts object", 1, 1, parts_cmd_parts },
		{ "list", NULL, NULL, "Display parts list", 0, 0, parts_cmd_parts_list },
		{ "save", NULL, "<parts-no> <file-name>", "Save parts texture to an image file",
			2, 2, parts_cmd_parts_save },
		{ "render", NULL, "<parts-no> <file-name>", "Render parts object to an image file",
			2, 2, parts_cmd_parts_render },
	};

	dbg_cmd_add_module("parts", sizeof(cmds)/sizeof(*cmds), cmds);
}

#else

void parts_debug_init(void) {}

#endif // DEBUGGER ENABLED
