/* Copyright (C) 2026 kichikuou <KichikuouChrome@gmail.com>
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

#include <stdlib.h>
#include <string.h>

#include "system4.h"
#include "system4/archive.h"
#include "system4/string.h"
#include "asset_manager.h"
#include "hll.h"

struct search_results {
	char **titles;
	int nr_titles;
};

struct search_context {
	struct search_results *results;
	const char *key;
};

static struct search_results search_results[ASSET_TYPE_MAX];

static int get_asset_type(int type)
{
	switch (type) {
	case 2: return ASSET_CG;
	case 3: return ASSET_FLAT;
	default: return -1;
	}
}

HLL_WARN_UNIMPLEMENTED(false, bool, AFAFactory, IsExistArchive, struct string *ArchiveName);

bool AFAFactory_LoadArchive(int type, struct string *archive_name)
{
	int t = get_asset_type(type);
	if (t < 0) {
		WARNING("Unknown asset type: %d", type);
		return false;
	}
	return asset_manager_load_archive(t, archive_name->text);
}

static void search_add_if_match(struct archive_data *data, void *user)
{
	struct search_context *ctx = user;
	char *title = archive_basename(data->name);
	if (!strstr(title, ctx->key)) {
		free(title);
		return;
	}
	struct search_results *r = ctx->results;
	r->titles = xrealloc(r->titles, (r->nr_titles + 1) * sizeof(char*));
	r->titles[r->nr_titles++] = title;
}

static int title_compare(const void *a, const void *b)
{
	return strcmp(*(char * const *)a, *(char * const *)b);
}

static void search_results_clear(struct search_results *r)
{
	for (int i = 0; i < r->nr_titles; i++) {
		free(r->titles[i]);
	}
	free(r->titles);
	r->titles = NULL;
	r->nr_titles = 0;
}

// AFAFactory in Evenicle uses this substring search for SearchTitle,
// PrefixSearchTitle and SuffixSearchTitle.
static int AFAFactory_SearchTitle(int type, struct string *name)
{
	int t = get_asset_type(type);
	if (t < 0) {
		WARNING("Unknown asset type: %d", type);
		return 0;
	}
	struct search_results *r = &search_results[t];
	search_results_clear(r);

	char *key = archive_basename(name->text);
	struct search_context ctx = { .results = r, .key = key };
	asset_for_each(t, search_add_if_match, &ctx);
	free(key);

	qsort(r->titles, r->nr_titles, sizeof(char*), title_compare);
	return r->nr_titles;
}

static int AFAFactory_GetCountOfSearchData(int type)
{
	int t = get_asset_type(type);
	return t < 0 ? 0 : search_results[t].nr_titles;
}

static void AFAFactory_GetSearchTitleByIndex(int type, int index, struct string **name)
{
	int t = get_asset_type(type);
	bool valid = t >= 0 && index >= 0 && index < search_results[t].nr_titles;
	free_string(*name);
	*name = cstr_to_string(valid ? search_results[t].titles[index] : "");
}

//int AFAFactory_GetCountOfData(int Type);
//void AFAFactory_GetTitleByIndex(int Type, int Index, struct string **Name);

HLL_LIBRARY(AFAFactory,
	    HLL_EXPORT(IsExistArchive, AFAFactory_IsExistArchive),
	    HLL_EXPORT(LoadArchive, AFAFactory_LoadArchive),
	    HLL_TODO_EXPORT(GetCountOfData, AFAFactory_GetCountOfData),
	    HLL_TODO_EXPORT(GetTitleByIndex, AFAFactory_GetTitleByIndex),
	    HLL_EXPORT(SearchTitle, AFAFactory_SearchTitle),
	    HLL_EXPORT(PrefixSearchTitle, AFAFactory_SearchTitle),
	    HLL_EXPORT(SuffixSearchTitle, AFAFactory_SearchTitle),
	    HLL_EXPORT(GetCountOfSearchData, AFAFactory_GetCountOfSearchData),
	    HLL_EXPORT(GetSearchTitleByIndex, AFAFactory_GetSearchTitleByIndex)
	    );
