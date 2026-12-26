/* frame_text.c: per-frame storage for the strings text elements draw.
 *
 * Two sets of heap chunks swap on every CC_Begin. Clay and the render
 * commands refer to the current set, and the previous one stays readable
 * until the next CC_Begin. A string never moves once copied, so memory is
 * bounded by what two frames draw. */

#include "internal.h"

#include <stdio.h>
#include <stdlib.h>

#define CC__CHUNK_SIZE 4096u

typedef struct CC__Chunk {
  struct CC__Chunk *next;
  size_t used, cap;
  char data[];
} CC__Chunk;

/* fill is the chunk the next copy goes into. Chunks after it are empty. */
typedef struct {
  CC__Chunk *head, *fill;
} CC__ChunkSet;

static CC__ChunkSet cc__sets[2];
static int cc__current = 0;

/* Called through a volatile pointer so the compiler cannot drop a wipe of
 * memory that is about to be freed. */
static void *(*const volatile cc__wipe)(void *, int, size_t) = memset;

/* Zero a set. Standard chunks it wrote to stay allocated for reuse when keep
 * is true, and everything else is freed. */
static void cc__set_recycle(CC__ChunkSet *set, bool keep) {
  CC__Chunk **link = &set->head;
  while (*link != NULL) {
    CC__Chunk *chunk = *link;
    bool reuse = keep && chunk->used > 0 && chunk->cap == CC__CHUNK_SIZE;
    cc__wipe(chunk->data, 0, chunk->used);
    chunk->used = 0;
    if (reuse) {
      link = &chunk->next;
    } else {
      *link = chunk->next;
      free(chunk);
    }
  }
  set->fill = set->head;
}

void cc__frame_text_begin(void) {
  cc__current ^= 1;
  cc__set_recycle(&cc__sets[cc__current], true);
}

const char *cc__frame_text_copy(const char *s, size_t length) {
  CC__ChunkSet *set = &cc__sets[cc__current];
  CC__Chunk *chunk = set->fill;
  size_t need = length + 1u;

  if (chunk == NULL || chunk->cap - chunk->used < need) {
    CC__Chunk *next = chunk != NULL ? chunk->next : NULL;
    if (next == NULL || next->cap < need) {
      size_t cap = need > CC__CHUNK_SIZE ? need : CC__CHUNK_SIZE;
      CC__Chunk *fresh = (CC__Chunk *)malloc(sizeof *fresh + cap);
      if (fresh == NULL) {
        fprintf(stderr, "ccompose: out of memory copying frame text\n");
        exit(EXIT_FAILURE);
      }
      *fresh = (CC__Chunk){.next = next, .cap = cap};
      if (chunk != NULL)
        chunk->next = fresh;
      else
        set->head = fresh;
      next = fresh;
    }
    chunk = set->fill = next;
  }

  char *copy = chunk->data + chunk->used;
  memcpy(copy, s, length);
  copy[length] = '\0';
  chunk->used += need;
  return copy;
}

bool cc__frame_text_is_previous(const char *p) {
  uintptr_t at = (uintptr_t)p;
  for (CC__Chunk *c = cc__sets[cc__current ^ 1].head; c != NULL; c = c->next) {
    if (at >= (uintptr_t)c->data && at < (uintptr_t)c->data + c->used)
      return true;
  }
  return false;
}

size_t cc__frame_text_bytes(void) {
  size_t bytes = 0;
  for (int i = 0; i < 2; ++i) {
    for (CC__Chunk *c = cc__sets[i].head; c != NULL; c = c->next)
      bytes += c->cap;
  }
  return bytes;
}

void cc__frame_text_shutdown(void) {
  cc__set_recycle(&cc__sets[0], false);
  cc__set_recycle(&cc__sets[1], false);
}

CC_String CC__FrameStr(const char *s) {
  if (s == NULL || s[0] == '\0') {
    return (CC_String){.isStaticallyAllocated = true, .length = 0, .chars = ""};
  }

  size_t length = strlen(s);
  return (CC_String){.isStaticallyAllocated = false,
                     .length = (int32_t)length,
                     .chars = cc__frame_text_copy(s, length)};
}
