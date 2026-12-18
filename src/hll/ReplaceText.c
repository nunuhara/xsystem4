/* Copyright (C) 2026 Nunuhara Cabbage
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
#include <string.h>
#include "system4.h"
#include "system4/hashtable.h"
#include "system4/string.h"
#include "hll.h"

/*
 * Text substitution library for the English version of Evenicle.
 */

struct trie_entry {
	struct trie_entry *children;
	struct string *replacement;
};

static struct trie_entry root = {0};

static void add_trie_entry(struct trie_entry *e, uint8_t *str, struct string *replacement)
{
	if (!str[0]) {
		if (e->replacement)
			free_string(e->replacement);
		e->replacement = string_ref(replacement);
		return;
	}
	if (!e->children)
		e->children = xcalloc(256, sizeof(struct trie_entry));
	add_trie_entry(&e->children[str[0]], str+1, replacement);
}

static struct string *get_trie_entry(struct trie_entry *e, uint8_t *str, size_t *match_size)
{
	if (!str[0] || !e->children)
		return e->replacement;
	size_t current_match_size = *match_size + 1;
	*match_size = current_match_size;
	struct string *match = get_trie_entry(&e->children[str[0]], str+1, match_size);
	if (match)
		return match;
	*match_size = current_match_size;
	return e->replacement;
}

void ReplaceText_ReplaceText(struct string **text)
{
	for (size_t i = 0; i < (*text)->size; i++) {
		size_t match_size = 0;
		struct string *rep = get_trie_entry(&root, (uint8_t*)(*text)->text+i,
				&match_size);
		if (rep) {
			size_t prefix_size = i;
			size_t suffix_size = (*text)->size - (i + match_size);
			struct string *out = string_alloc(prefix_size + rep->size + suffix_size);
			memcpy(out->text, (*text)->text, prefix_size);
			memcpy(out->text + prefix_size, rep->text, rep->size);
			memcpy(out->text + prefix_size + rep->size,
					(*text)->text + prefix_size + match_size, suffix_size);
			free_string(*text);
			*text = out;
			i = prefix_size + rep->size - 1;
		}
	}
}

void ReplaceText_ReplaceTextExact(struct string **text)
{
	size_t match_size = 0;
	struct string *out = get_trie_entry(&root, (uint8_t*)(*text)->text,
			&match_size);
	if (out) {
		free_string(*text);
		*text = string_ref(out);
	}
}

void ReplaceText_AddReplacement(struct string *text1, struct string *text2)
{
	if (text1->size < 1 || text1->text[0] == '\0')
		return;
	add_trie_entry(&root, (uint8_t*)text1->text, text2);
}

HLL_WARN_UNIMPLEMENTED(false, bool, ReplaceText, WordExists, struct string*);

static void ReplaceText_ModuleInit(void)
{
}

static void free_trie(struct trie_entry *e)
{
	if (e->replacement)
		free_string(e->replacement);
	if (e->children) {
		for (int i = 0; i < 256; i++) {
			free_trie(&e->children[i]);
		}
		free(e->children);
	}
}

static void ReplaceText_ModuleFini(void)
{
	free_trie(&root);
	memset(&root, 0, sizeof(root));
}

HLL_LIBRARY(ReplaceText,
	    HLL_EXPORT(_ModuleInit, ReplaceText_ModuleInit),
	    HLL_EXPORT(_ModuleFini, ReplaceText_ModuleFini),
	    HLL_EXPORT(ReplaceText, ReplaceText_ReplaceText),
	    HLL_EXPORT(ReplaceTextExact, ReplaceText_ReplaceTextExact),
	    HLL_EXPORT(AddReplacement, ReplaceText_AddReplacement),
	    HLL_EXPORT(WordExists, ReplaceText_WordExists)
	    );
