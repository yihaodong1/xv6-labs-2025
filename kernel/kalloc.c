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
  uint32 nfree;  // number of free pages
} kmem[NCPU];

void
kinit()
{
  for(int i = 0; i < NCPU; i++) {
    initlock(&kmem[i].lock, "kmem");
    kmem[i].freelist = 0;
    kmem[i].nfree = 0;
  }
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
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
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem[cpu].lock);
  r->next = kmem[cpu].freelist;
  kmem[cpu].freelist = r;
  kmem[cpu].nfree++;
  release(&kmem[cpu].lock);
  pop_off();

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
  acquire(&kmem[cpu].lock);
  r = kmem[cpu].freelist;
  if(r){
    kmem[cpu].freelist = r->next;
    kmem[cpu].nfree--;
  }
  release(&kmem[cpu].lock);

  if(r == 0) {
    // If the current CPU's freelist is empty, try to steal a page from other CPUs
    for(int i = 0; i < NCPU; i++) {
      if(i == cpu) continue; // Skip the current CPU
      acquire(&kmem[i].lock);
      r = kmem[i].freelist;
      if(r) {
        // steal nfree/2 pages from this CPU's freelist
        int steal_count = kmem[i].nfree / 2;
        if (steal_count > 0) {
          struct run *steal_head = r;
          struct run *steal_tail = r;
          for(int j = 1; j < steal_count && steal_tail->next; j++) {
            steal_tail = steal_tail->next;
          }
          kmem[i].freelist = steal_tail->next;
          steal_tail->next = kmem[cpu].freelist;
          kmem[i].nfree -= steal_count;
          r = steal_head;
          acquire(&kmem[cpu].lock);
          kmem[cpu].freelist = steal_head->next;
          kmem[cpu].nfree += steal_count - 1;
          release(&kmem[cpu].lock);
          release(&kmem[i].lock);
          break;
        }else if(kmem[i].nfree > 0) {
          // If nfree is 1, steal that one page
          kmem[i].freelist = r->next;
          kmem[i].nfree--;
          release(&kmem[i].lock);
          break;
        }
      }
      release(&kmem[i].lock);
    }
  }
  pop_off();

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
