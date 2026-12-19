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

#include <assert.h>
#include "system4.h"
#include "system4/cg.h"
#include "system4/string.h"

#include "xsystem4.h"
#include "asset_manager.h"
#include "parts.h"
#include "parts_internal.h"

static struct parts_construction_process *get_cproc(int parts_no, int state)
{
	return parts_get_construction_process(parts_get(parts_no), state);
}

void parts_cp_op_free(struct parts_cp_op *op)
{
	switch (op->type) {
	case PARTS_CP_CREATE:
	case PARTS_CP_CREATE_PIXEL_ONLY:
	case PARTS_CP_FILL:
	case PARTS_CP_FILL_ALPHA_COLOR:
	case PARTS_CP_FILL_AMAP:
	case PARTS_CP_FILL_WITH_ALPHA:
	case PARTS_CP_DRAW_RECT:
	case PARTS_CP_DRAW_LINE:
	case PARTS_CP_GRAY_FILTER:
		break;
	case PARTS_CP_CG:
		free_string(op->cg.name);
		break;
	case PARTS_CP_DRAW_CUT_CG:
	case PARTS_CP_COPY_CUT_CG:
		free_string(op->cut_cg.cg_name);
		break;
	case PARTS_CP_DRAW_TEXT:
	case PARTS_CP_COPY_TEXT:
		free_string(op->text.text);
		break;
	}
	free(op);
}

void parts_add_cp_op(struct parts_construction_process *cproc, struct parts_cp_op *op)
{
	TAILQ_INSERT_TAIL(&cproc->ops, op, entry);
}

bool PE_ClearPartsConstructionProcess(int parts_no, int state);

bool PE_AddCreateToPartsConstructionProcess(int parts_no, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CREATE;
	op->create.w = w;
	op->create.h = h;
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddCreatePixelOnlyToPartsConstructionProcess(int parts_no, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CREATE_PIXEL_ONLY;
	op->create.w = w;
	op->create.h = h;
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddCreateCGToProcess(int parts_no, struct string *cg_name, int state)
{
	if (!parts_state_valid(--state))
		return false;

	if (!asset_exists_by_name(ASSET_CG, cg_name->text, NULL)) {
		WARNING("Invalid CG name: %s", display_sjis0(cg_name->text));
		return false;
	}

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_CG;
	op->cg.name = string_ref(cg_name);
	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int r, int g, int b, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = 255
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillAlphaColorToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int r, int g, int b, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_ALPHA_COLOR;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillAMapToPartsConstructionProcess(int parts_no, int x, int y, int w, int h, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_AMAP;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = 0, .g = 0, .b = 0, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillWithAlphaToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_FILL_WITH_ALPHA;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddFillGradationHorizonToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int top_r, int top_g, int top_b, int bot_r, int bot_g, int bot_b, int state);

bool PE_AddDrawRectToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_DRAW_RECT;
	op->fill = (struct parts_cp_fill) {
		.x = x, .y = y, .w = w, .h = h,
		.r = r, .g = g, .b = b, .a = 255
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddDrawLineToPartsConstructionProcess(int parts_no, int x1, int y1, int x2, int y2,
		int r, int g, int b, int a, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_DRAW_LINE;
	op->line = (struct parts_cp_line) {
		.x1 = x1, .y1 = y1, .x2 = x2, .y2 = y2,
		.r = r, .g = g, .b = b, .a = a
	};

	parts_add_cp_op(cproc, op);
	return true;
}

static bool add_cut_cg(int parts_no, enum parts_cp_op_type type, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type,
		bool scale, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct cg_metrics metrics;
	if (!asset_cg_get_metrics_by_name(cg_name->text, &metrics)) {
		WARNING("Invalid CG name: %s", display_sjis0(cg_name->text));
		return false;
	}

	if (!scale) {
		sw = max(sw, dw);
		sh = max(sh, dh);
	}
	Rectangle src = { sx, sy, sw, sh };
	Rectangle cg_rect = { 0, 0, metrics.w, metrics.h };
	Rectangle clipped = { 0, 0, 0, 0 };
	SDL_IntersectRect(&src, &cg_rect, &clipped);
	if (!scale) {
		dw = clipped.w;
		dh = clipped.h;
	}

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = type;
	op->cut_cg = (struct parts_cp_cut_cg) {
		.cg_name = string_ref(cg_name),
		.dx = dx, .dy = dy, .dw = dw, .dh = dh,
		.sx = clipped.x, .sy = clipped.y, .sw = clipped.w, .sh = clipped.h,
		.interp_type = interp_type
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddDrawCutCGToPartsConstructionProcess(int parts_no, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type, int state)
{
	return add_cut_cg(parts_no, PARTS_CP_DRAW_CUT_CG, cg_name, dx, dy, dw, dh,
			sx, sy, sw, sh, interp_type, false, state);
}

bool PE_AddCopyCutCGToPartsConstructionProcess(int parts_no, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type, int state)
{
	return add_cut_cg(parts_no, PARTS_CP_COPY_CUT_CG, cg_name, dx, dy, dw, dh,
			sx, sy, sw, sh, interp_type, false, state);
}

bool PE_AddDrawCutCGScaleToPartsConstructionProcess(int parts_no, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type, int state)
{
	return add_cut_cg(parts_no, PARTS_CP_DRAW_CUT_CG, cg_name, dx, dy, dw, dh,
			sx, sy, sw, sh, interp_type, true, state);
}

bool PE_AddCopyCutCGScaleToPartsConstructionProcess(int parts_no, struct string *cg_name,
		int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int interp_type, int state)
{
	return add_cut_cg(parts_no, PARTS_CP_COPY_CUT_CG, cg_name, dx, dy, dw, dh,
			sx, sy, sw, sh, interp_type, true, state);
}

bool PE_AddGrayFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		bool full_size, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_construction_process *cproc = get_cproc(parts_no, state);
	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = PARTS_CP_GRAY_FILTER;
	op->filter = (struct parts_cp_filter) {
		.x = x, .y = y, .w = w, .h = h,
		.full_size = full_size
	};

	parts_add_cp_op(cproc, op);
	return true;
}

bool PE_AddAddFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, bool full_size, int state);
bool PE_AddMulFilterToPartsConstructionProcess(int parts_no, int x, int y, int w, int h,
		int r, int g, int b, bool full_size, int state);
bool PE_AddDrawLineToPartsConstructionProcess(int parts_no, int x1, int y1, int x2, int y2,
		int r, int g, int b, int a, int state);

static bool add_text_to_cproc(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, float scale_x, float space_scale_x,
		float x_offset, bool advance_edges, int state, enum parts_cp_op_type op_type)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts_cp_op *op = xcalloc(1, sizeof(struct parts_cp_op));
	op->type = op_type;
	op->text = (struct parts_cp_text) {
		.text = string_dup(text),
		.x = x,
		.y = y,
		.line_space = line_space,
		.x_offset = x_offset,
		.style = {
			.face = type,
			.size = size,
			.bold_width = bold_weight,
			.weight = 0,
			.edge_left = edge_weight,
			.edge_up = edge_weight,
			.edge_right = edge_weight,
			.edge_down = edge_weight,
			.color = { r, g, b, 255 },
			.edge_color = { edge_r, edge_g, edge_b, 255 },
			.scale_x = scale_x,
			.space_scale_x = space_scale_x,
			.font_spacing = char_space,
			.advance_edges = advance_edges
		}
	};

	parts_add_cp_op(get_cproc(parts_no, state), op);
	return true;
}

bool PE_AddDrawTextToPartsConstructionProcess(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, int state)
{
	return add_text_to_cproc(parts_no, x, y, text, type, size, r, g, b, bold_weight,
			edge_r, edge_g, edge_b, edge_weight, char_space, line_space,
			1.0f, 1.0f, 0.0f, true, state, PARTS_CP_DRAW_TEXT);
}

bool PE_AddCopyTextToPartsConstructionProcess(int parts_no, int x, int y, struct string *text,
		int type, int size, int r, int g, int b, float bold_weight,
		int edge_r, int edge_g, int edge_b, float edge_weight,
		int char_space, int line_space, int state)
{
	return add_text_to_cproc(parts_no, x, y, text, type, size, r, g, b, bold_weight,
			edge_r, edge_g, edge_b, edge_weight, char_space, line_space,
			1.0f, 1.0f, 0.0f, true, state, PARTS_CP_COPY_TEXT);
}

bool PE_Parts_AddDrawTextToPartsConstructionProcess2(int parts_no, int x, int y,
		struct string *text, int type, int size, int r, int g, int b,
		float bold_weight, int edge_r, int edge_g, int edge_b, float edge_weight,
		float char_space, float x_offset, float scale_x, float space_scale_x,
		int line_space, int state)
{
	return add_text_to_cproc(parts_no, x, y, text, type, size, r, g, b, bold_weight,
			edge_r, edge_g, edge_b, edge_weight, char_space, line_space,
			scale_x, space_scale_x, x_offset, false, state, PARTS_CP_DRAW_TEXT);
}

bool PE_Parts_AddCopyTextToPartsConstructionProcess2(int parts_no, int x, int y,
		struct string *text, int type, int size, int r, int g, int b,
		float bold_weight, int edge_r, int edge_g, int edge_b, float edge_weight,
		float char_space, float x_offset, float scale_x, float space_scale_x,
		int line_space, int state)
{
	return add_text_to_cproc(parts_no, x, y, text, type, size, r, g, b, bold_weight,
			edge_r, edge_g, edge_b, edge_weight, char_space, line_space,
			scale_x, space_scale_x, x_offset, false, state, PARTS_CP_COPY_TEXT);
}

void PE_add_construct_process(int parts_no, int state, const struct parts_cp_command *cmd)
{
	switch (cmd->type) {
	case PARTS_CP_CMD_CREATE:
		PE_AddCreateToPartsConstructionProcess(parts_no, cmd->dw, cmd->dh, state);
		break;
	case PARTS_CP_CMD_CREATE_PIXEL_ONLY:
		PE_AddCreatePixelOnlyToPartsConstructionProcess(parts_no, cmd->dw, cmd->dh, state);
		break;
	case PARTS_CP_CMD_CREATE_CG:
		PE_AddCreateCGToProcess(parts_no, cmd->cg_name, state);
		break;
	case PARTS_CP_CMD_FILL:
		PE_AddFillToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->r, cmd->g, cmd->b, state);
		break;
	case PARTS_CP_CMD_FILL_ALPHA_COLOR:
		PE_AddFillAlphaColorToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->r, cmd->g, cmd->b, cmd->a, state);
		break;
	case PARTS_CP_CMD_FILL_AMAP:
		PE_AddFillAMapToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->a, state);
		break;
	case PARTS_CP_CMD_FILL_WITH_ALPHA:
		PE_AddFillWithAlphaToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->r, cmd->g, cmd->b, cmd->a, state);
		break;
	case PARTS_CP_CMD_DRAW_TEXT:
		PE_AddDrawTextToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->text, cmd->font_type, cmd->font_size,
				cmd->font_r, cmd->font_g, cmd->font_b, cmd->bold_weight,
				cmd->edge_r, cmd->edge_g, cmd->edge_b, cmd->edge_weight,
				cmd->char_space, cmd->line_space, state);
		break;
	case PARTS_CP_CMD_COPY_TEXT:
		PE_AddCopyTextToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->text, cmd->font_type, cmd->font_size,
				cmd->font_r, cmd->font_g, cmd->font_b, cmd->bold_weight,
				cmd->edge_r, cmd->edge_g, cmd->edge_b, cmd->edge_weight,
				cmd->char_space, cmd->line_space, state);
		break;
	case PARTS_CP_CMD_FILL_GRADATION_HORIZON:
		WARNING("AddConstructProcess: FillGradationHorizon unimplemented");
		break;
	case PARTS_CP_CMD_DRAW_RECT:
		PE_AddDrawRectToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->r, cmd->g, cmd->b, state);
		break;
	case PARTS_CP_CMD_CUT_CG_BLEND:
		PE_AddDrawCutCGToPartsConstructionProcess(parts_no, cmd->cg_name,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->sx, cmd->sy, cmd->sw, cmd->sh,
				cmd->interp_type, state);
		break;
	case PARTS_CP_CMD_CUT_CG_COPY:
		PE_AddCopyCutCGToPartsConstructionProcess(parts_no, cmd->cg_name,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->sx, cmd->sy, cmd->sw, cmd->sh,
				cmd->interp_type, state);
		break;
	case PARTS_CP_CMD_CUT_CG_SCALE_BLEND:
		PE_AddDrawCutCGScaleToPartsConstructionProcess(parts_no, cmd->cg_name,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->sx, cmd->sy, cmd->sw, cmd->sh,
				cmd->interp_type, state);
		break;
	case PARTS_CP_CMD_CUT_CG_SCALE_COPY:
		PE_AddCopyCutCGScaleToPartsConstructionProcess(parts_no, cmd->cg_name,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->sx, cmd->sy, cmd->sw, cmd->sh,
				cmd->interp_type, state);
		break;
	case PARTS_CP_CMD_GRAY_FILTER:
		PE_AddGrayFilterToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->dw, cmd->dh, cmd->full_size, state);
		break;
	case PARTS_CP_CMD_ADD_FILTER:
		WARNING("AddConstructProcess: AddFilter unimplemented");
		break;
	case PARTS_CP_CMD_MUL_FILTER:
		WARNING("AddConstructProcess: MulFilter unimplemented");
		break;
	case PARTS_CP_CMD_DRAW_LINE:
		PE_AddDrawLineToPartsConstructionProcess(parts_no,
				cmd->dx, cmd->dy, cmd->dx2, cmd->dy2, cmd->r, cmd->g, cmd->b, cmd->a, state);
		break;
	default:
		WARNING("AddConstructProcess: unknown command %d", cmd->type);
		break;
	}
}

static bool build_create(struct parts *parts, struct parts_construction_process *cproc,
		struct parts_cp_create *op)
{
	gfx_delete_texture(&cproc->common.texture);
	gfx_init_texture_rgba(&cproc->common.texture, op->w, op->h, (SDL_Color){0,0,0,255});
	if (!cproc->common.texture.handle)
		return false;
	parts_set_dims(parts, &cproc->common, op->w, op->h);
	return true;
}

static bool build_create_pixel_only(struct parts *parts, struct parts_construction_process *cproc,
		struct parts_cp_create *op)
{
	gfx_delete_texture(&cproc->common.texture);
	gfx_init_texture_rgb(&cproc->common.texture, op->w, op->h, (SDL_Color){0,0,0,255});
	if (!cproc->common.texture.handle)
		return false;
	parts_set_dims(parts, &cproc->common, op->w, op->h);
	return true;
}

static bool build_cg(struct parts *parts, struct parts_construction_process *cproc, struct parts_cp_cg *op)
{
	struct cg *cg = asset_cg_load_by_name(op->name->text, NULL);
	if (!cg)
		return false;
	gfx_delete_texture(&cproc->common.texture);
	gfx_init_texture_with_cg(&cproc->common.texture, cg);
	parts_set_dims(parts, &cproc->common, cg->metrics.w, cg->metrics.h);
	cg_free(cg);
	return true;
}

static bool build_fill(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	// XXX: original engine returns true but doesn't draw the parts object
	if (op->w == 0 || op->h == 0)
		return true;
	gfx_fill(&cproc->common.texture, op->x, op->y, op->w, op->h, op->r, op->g, op->b);
	return true;
}

static bool build_fill_alpha_color(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	if (op->w == 0 || op->h == 0)
		return true;
	gfx_fill_alpha_color(&cproc->common.texture, op->x, op->y, op->w, op->h, op->r, op->g, op->b, op->a);
	return true;
}

static bool build_fill_amap(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	if (op->w == 0 || op->h == 0)
		return true;
	gfx_fill_amap(&cproc->common.texture, op->x, op->y, op->w, op->h, op->a);
	return true;
}

static bool build_fill_with_alpha(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	if (op->w == 0 || op->h == 0)
		return true;
	gfx_fill_with_alpha(&cproc->common.texture, op->x, op->y, op->w, op->h, op->r, op->g, op->b, op->a);
	return true;
}

static bool build_draw_rect(struct parts_construction_process *cproc, struct parts_cp_fill *op)
{
	if (!cproc->common.texture.handle)
		return false;
	if (op->w == 0 || op->h == 0)
		return true;
	int x2 = op->x + op->w - 1;
	int y2 = op->y + op->h - 1;
	gfx_draw_line(&cproc->common.texture, op->x, op->y, x2, op->y, op->r, op->g, op->b);
	gfx_draw_line(&cproc->common.texture, op->x, op->y, op->x, y2, op->r, op->g, op->b);
	gfx_draw_line(&cproc->common.texture, x2, op->y, x2, y2, op->r, op->g, op->b);
	gfx_draw_line(&cproc->common.texture, op->x, y2, x2, y2, op->r, op->g, op->b);
	return true;
}

static bool build_draw_line(struct parts_construction_process *cproc, struct parts_cp_line *op)
{
	if (!cproc->common.texture.handle)
		return false;
	gfx_draw_line(&cproc->common.texture, op->x1, op->y1, op->x2, op->y2, op->r, op->g, op->b);
	gfx_draw_line_to_amap(&cproc->common.texture, op->x1, op->y1, op->x2, op->y2, op->a);
	return true;
}

static bool build_draw_cut_cg(struct parts_construction_process *cproc, struct parts_cp_cut_cg *op)
{
	if (!cproc->common.texture.handle)
		return false;
	if (op->sw <= 0 || op->sh <= 0)
		return false;

	struct cg *cg = asset_cg_load_by_name(op->cg_name->text, NULL);
	assert(cg);

	Texture src;
	gfx_init_texture_with_cg(&src, cg);
	cg_free(cg);

	gfx_copy_stretch_blend_amap(&cproc->common.texture, op->dx, op->dy, op->dw, op->dh,
			&src, op->sx, op->sy, op->sw, op->sh);
	gfx_delete_texture(&src);
	return true;
}

static bool build_copy_cut_cg(struct parts_construction_process *cproc, struct parts_cp_cut_cg *op)
{
	if (!cproc->common.texture.handle)
		return false;
	if (op->sw <= 0 || op->sh <= 0)
		return false;

	struct cg *cg = asset_cg_load_by_name(op->cg_name->text, NULL);
	assert(cg);

	Texture src;
	gfx_init_texture_with_cg(&src, cg);
	cg_free(cg);

	gfx_copy_stretch_with_alpha_map(&cproc->common.texture, op->dx, op->dy, op->dw, op->dh,
			&src, op->sx, op->sy, op->sw, op->sh);
	gfx_delete_texture(&src);
	return true;
}

static void build_text(struct parts_construction_process *cproc, struct parts_cp_text *op,
		bool blend)
{
	struct string *text = string_dup(op->text);
	char *line = text->text;
	int y = op->y;
	for (;;) {
		char *end = strchr(line, '\n');
		if (end)
			*end = 0;
		if (!blend) {
			int w = ceilf(op->x_offset + gfx_size_text(&op->style, line));
			int h = ceilf(op->style.size + op->style.edge_up + op->style.edge_down);
			gfx_fill_with_alpha(&cproc->common.texture, op->x, y, w, h,
					op->style.edge_color.r, op->style.edge_color.g,
					op->style.edge_color.b, 0);
		}
		gfx_render_text(&cproc->common.texture, op->x + op->x_offset, y, line,
				&op->style, blend);
		if (!end)
			break;
		line = end + 1;
		y += text_style_height(&op->style) + op->line_space;
	}
	free_string(text);
}

static bool build_draw_text(struct parts_construction_process *cproc, struct parts_cp_text *op)
{
	if (!cproc->common.texture.handle)
		return false;
	build_text(cproc, op, true);
	return true;
}

static bool build_copy_text(struct parts_construction_process *cproc, struct parts_cp_text *op)
{
	if (!cproc->common.texture.handle)
		return false;
	build_text(cproc, op, false);
	return true;
}

static bool build_gray_filter(struct parts_construction_process *cproc, struct parts_cp_filter *op)
{
	if (!cproc->common.texture.handle)
		return false;
	int x = op->x, y = op->y, w = op->w, h = op->h;
	if (op->full_size) {
		x = 0; y = 0;
		w = cproc->common.texture.w;
		h = cproc->common.texture.h;
	}

	gfx_copy_grayscale(&cproc->common.texture, x, y, &cproc->common.texture, x, y, w, h);
	return true;
}

static bool build_op(struct parts *parts, struct parts_construction_process *cproc,
		struct parts_cp_op *op)
{
	switch (op->type) {
	case PARTS_CP_CREATE:
		return build_create(parts, cproc, &op->create);
	case PARTS_CP_CREATE_PIXEL_ONLY:
		return build_create_pixel_only(parts, cproc, &op->create);
	case PARTS_CP_CG:
		return build_cg(parts, cproc, &op->cg);
	case PARTS_CP_FILL:
		return build_fill(cproc, &op->fill);
	case PARTS_CP_FILL_ALPHA_COLOR:
		return build_fill_alpha_color(cproc, &op->fill);
	case PARTS_CP_FILL_AMAP:
		return build_fill_amap(cproc, &op->fill);
	case PARTS_CP_FILL_WITH_ALPHA:
		return build_fill_with_alpha(cproc, &op->fill);
	case PARTS_CP_DRAW_RECT:
		return build_draw_rect(cproc, &op->fill);
	case PARTS_CP_DRAW_LINE:
		return build_draw_line(cproc, &op->line);
	case PARTS_CP_DRAW_CUT_CG:
		return build_draw_cut_cg(cproc, &op->cut_cg);
	case PARTS_CP_COPY_CUT_CG:
		return build_copy_cut_cg(cproc, &op->cut_cg);
	case PARTS_CP_DRAW_TEXT:
		return build_draw_text(cproc, &op->text);
	case PARTS_CP_COPY_TEXT:
		return build_copy_text(cproc, &op->text);
	case PARTS_CP_GRAY_FILTER:
		return build_gray_filter(cproc, &op->filter);
	}
	return true;
}

bool parts_build_construction_process(struct parts *parts,
		struct parts_construction_process *cproc)
{
	struct parts_cp_op *op = cproc->last_built
		? TAILQ_NEXT(cproc->last_built, entry)
		: TAILQ_FIRST(&cproc->ops);
	for (; op; op = TAILQ_NEXT(op, entry)) {
		if (!build_op(parts, cproc, op)) {
			cproc->last_built = NULL;
			return false;
		}
		cproc->last_built = op;
	}
	parts_dirty(parts);
	return true;
}

bool PE_BuildPartsConstructionProcess(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	return parts_build_construction_process(parts, cproc);
}

bool parts_clear_construction_process(struct parts_construction_process *cproc)
{
	while (!TAILQ_EMPTY(&cproc->ops)) {
		struct parts_cp_op *op = TAILQ_FIRST(&cproc->ops);
		TAILQ_REMOVE(&cproc->ops, op, entry);
		parts_cp_op_free(op);
	}
	cproc->last_built = NULL;
	return true;
}

bool PE_ClearPartsConstructionProcess(int parts_no, int state)
{
	if (!parts_state_valid(--state))
		return false;
	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	return parts_clear_construction_process(cproc);
}

bool PE_SetPartsConstructionSurfaceArea(int parts_no, int x, int y, int w, int h, int state)
{
	if (!parts_state_valid(--state))
		return false;

	struct parts *parts = parts_get(parts_no);
	struct parts_construction_process *cproc = parts_get_construction_process(parts, state);
	parts_set_surface_area(parts, &cproc->common, x, y, w, h);
	return true;
}
