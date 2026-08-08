// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};



struct {
  struct spinlock lock;
  struct run *freelist;
  struct run *tail;
  uint32 nfree;  // number of free pages
} kmem[NCPU];

void
kinit()
{
  for(int i = 0; i < NCPU; i++) {
    initlock(&kmem[i].lock, "kmem");
    kmem[i].freelist = 0;
    kmem[i].tail = 0;
    kmem[i].nfree = 0;
  }
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  int cpu = 0;

  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE){
    // At boot only one CPU is freeing this initial range.  Spread the pages
    // across all per-CPU lists so that newly-started CPUs do not immediately
    // contend while stealing from the bootstrap CPU.
    memset(p, 1, PGSIZE);
    struct run *r = (struct run*)p;

    acquire(&kmem[cpu].lock);
    if(kmem[cpu].freelist == 0)
      kmem[cpu].tail = r;
    r->next = kmem[cpu].freelist;
    kmem[cpu].freelist = r;
    kmem[cpu].nfree++;
    release(&kmem[cpu].lock);

    cpu = (cpu + 1) % NCPU;
  }
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  push_off();
  int cpu = cpuid();
  pop_off();
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem[cpu].lock);
  if(kmem[cpu].freelist == 0)
    kmem[cpu].tail = r;
  r->next = kmem[cpu].freelist;
  kmem[cpu].freelist = r;
  kmem[cpu].nfree++;
  release(&kmem[cpu].lock);

}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  push_off();
  int cpu = cpuid();
  pop_off();
  acquire(&kmem[cpu].lock);
  r = kmem[cpu].freelist;
  if(r){
    kmem[cpu].freelist = r->next;
    kmem[cpu].nfree--;
    if(kmem[cpu].freelist == 0)
      kmem[cpu].tail = 0;
  }
  release(&kmem[cpu].lock);

  if(r == 0) {
    // Move a donor's whole list in O(1).  The tail pointer lets us merge the
    // remainder into the local list without walking either list while locked.
    for(int step = 1; step < NCPU; step++) {
      int i = (cpu + step) % NCPU;
      acquire(&kmem[i].lock);
      r = kmem[i].freelist;
      if(r) {
        struct run *tail = kmem[i].tail;
        uint32 stolen = kmem[i].nfree;
        kmem[i].freelist = 0;
        kmem[i].tail = 0;
        kmem[i].nfree = 0;
        release(&kmem[i].lock);

        // Return the first page and cache the remainder on this CPU.
        struct run *rest = r->next;
        r->next = 0;
        if(rest) {
          acquire(&kmem[cpu].lock);
          tail->next = kmem[cpu].freelist;
          if(kmem[cpu].freelist == 0)
            kmem[cpu].tail = tail;
          kmem[cpu].freelist = rest;
          kmem[cpu].nfree += stolen - 1;
          release(&kmem[cpu].lock);
        }
        break;
      }
      release(&kmem[i].lock);
    }
  }

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
