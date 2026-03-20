/*
 * This is a C implementation of malloc( ) and free( ), based on the buddy
 * memory allocation algorithm.
 *
 * Rename this file to heap.c before adding your comments
 *
 * Compile: gcc heap.c driver_cpg.c
 * Execute: ./a.out
 *
 */
#include <assert.h>
#include <stdio.h> // printf
/*
 * The following global variables are used to simulate memory allocation
 * Cortex-M's SRAM space.
 */
// Heap
char array[0x8000];          // simulate SRAM: 0x2000.0000 - 0x2000.7FFF
int heap_top = 0x20001000;   // the top of heap space
int heap_bot = 0x20004FE0;   // the address of the last 32B in heap
short max_size = 0x00004000; // maximum allocation: 16KB = 2^14
short min_size = 0x00000020; // minimum allocation: 32B = 2^5

// Memory Control Block: 2^10B = 1KB space
int mcb_top = 0x20006800;    // the top of MCB
int mcb_bot = 0x20006BFE;    // the address of the last MCB entry
int mcb_ent_sz = 0x00000002; // 2B per MCB entry
int mcb_total = 512;         // # MCB entries: 2^9 = 512 entries

/*
 * Convert a Cortex SRAM address to the corresponding array index.
 * @param  sram_addr address of Cortex-M's SRAM space starting at 0x20000000.
 * @return array index.
 */
int m2a(int sram_addr) {
  // Subtract 0x20000000 from the provided sram_addr so that it fits within the 0x8000 size array
	// sram spans from 20000000-20007FFF so the allocation of 0x8000 space works to simulate sram
  int index = sram_addr - 0x20000000;
	// return the index in this heap file's char array that the provided sram_addr corresponds to
  return index;
}

/*
 * Reverse an array index back to the corresponding Cortex SRAM address.
 * @param  array index.
 * @return the corresponding Cortex-M's SRAM address in an integer.
 */
int a2m(int array_index) {
  //  Return 0x20000000 + the provided array_index to get the sram_addr that is simulated
	//	by the char array at the provided array_index
  return array_index + 0x20000000;
}

/*
 * In case if you want to print out, all array elements that correspond
 * to MCB: 0x2006800 - 0x20006C00.
 */
void printArray() {
  printf("memory ............................\n");
  // word aligned iteration on the char array to the first of each 32 bits
  for (int i = 0; i < 0x8000; i += 4) {
		// if the sram_addr represented by the array index within mcb
    if (a2m(i) >= 0x20006800) {
			// print "sram_addr_16 = 2bytes at i_16 (2bytes at i_10)"
      printf("%x = %x(%d)\n", a2m(i), *(short *)&array[i], *(short *)&array[i]);
    }
		// if the sram_addr represented by the address of the last two bytes of the word at or beyond mcb
    if (a2m(i + 2) >= 0x20006800) {
			// print "sram_addr_16 = 2bytes at i+2_16 (2bytes at i+2_10)"
      printf("%x = %x(%d)\n", a2m(i + 2), *(short *)&array[i + 2],
             *(short *)&array[i + 2]);
    }
  }
}

/*
 * Print out the memory managed by mcb, showing used segments
 * and the value of the mcb's
 */
void printMemory() {
  printf("memory map ............................\n");
  int segment_size = 512;
  char memory[0x8000];
  for (int i = 0; i < 0x8000; i++) {
    memory[i] = '.';
  }
  // for each mcb, mark corresponding memory as used
  for (int mcb_addr = mcb_top; mcb_addr <= mcb_bot; mcb_addr += 2) {
    if ((*(short *)&array[m2a(mcb_addr)] & 0x01) != 0) {
      int heap_val = *(short *)&array[m2a(mcb_addr)];
      heap_val = (heap_val / 2) * 2;
      int heap_start = heap_top + (mcb_addr - mcb_top) * 16;
      int heap_end = heap_start + heap_val;
      for (int x = heap_start; x < heap_end; x += segment_size) {
        memory[m2a(x)] = 'X';
      }
    }
  }
  printf("mcb\t\tmcb Address\tHeap Address\tUsed?\tmcb Value\n");
  for (int addr = heap_top; addr < heap_bot; addr += segment_size) {
    int mcb_addr = mcb_top + (addr - heap_top) / 16;
    int mcb_index = (mcb_addr - mcb_top) / mcb_ent_sz;
    int heap_value = *(short *)&array[m2a(mcb_addr)];
    printf("mcb[%3d]\t%x\t%x\t%3c\t%4d\n", mcb_index, mcb_addr, addr,
           memory[m2a(addr)], heap_value);
  }
}

/*
 * _ralloc is _kalloc's helper function that is recursively called to
 * allocate a requested space, using the buddy memory allocaiton algorithm.
 * Implement it by yourself in step 1.
 *
 * @param  size  the size of a requested memory space
 * @param  left_mcb_addr  the address of the left boundary of MCB entries to
 examine
 * @param  right_mcb_addr the address of the right boundary of MCB entries to
 examine
 * @return the address of Cortex-M's SRAM space. While the computation is
 *         made in integers, cast it to (void *). The gcc compiler gives
 *         a warning sign:
                cast to 'void *' from smaller integer type 'int'
 *         Simply ignore it.
 */
void *_ralloc(int size, int left_mcb_addr, int right_mcb_addr) {
  // initial parameter computation
  //  identify total mcb_addr_space by subtracting left mcb boundary from right mcb boundary 
	//	then add 2 bytes to include last address
  int entire_mcb_addr_space = right_mcb_addr - left_mcb_addr + mcb_ent_sz;
	//	identify half of mcb_addr_space by dividing mcb_addr_space by 2
  int half_mcb_addr_space = entire_mcb_addr_space / 2;
	//	find the mcb_addr at the midpoint by adding the left boundary address to the halfway space boundary 
  int midpoint_mcb_addr = left_mcb_addr + half_mcb_addr_space;
	//	return variable of beginning of allocated space
  int heap_addr = 0;
	//	As each MCB entry is 2B, multiply mcb_addr_space by 16 to get actual heap size
  int act_entire_heap_size = entire_mcb_addr_space * 16;
	//	As each MCB entry is 2B, multiply half_mcb_addr_space by 16(bit value of 2B) 
	//	to get actual half_heap size
  int act_half_heap_size = half_mcb_addr_space * 16;

  // base case
  //	if the requested memory space <= half of heap size
  if (size <= act_half_heap_size) {
		//	recursively attempt to allocate memory in left half of heap
    void *heap_addr =
        _ralloc(size, left_mcb_addr, midpoint_mcb_addr - mcb_ent_sz);
		// if left allocation fails/heap_addr still = 0
    if (heap_addr == 0) {
			// try right half allocation
      return _ralloc(size, midpoint_mcb_addr, right_mcb_addr);
    }
		//	if midpoint block is not allocated/ value == 0
    if ((array[m2a(midpoint_mcb_addr)] & 0x01) == 0) {
			//	write act_half_heap_size to midpoint block 
			*(short *)&array[m2a(midpoint_mcb_addr)] = act_half_heap_size;
    }
		// return heap address for access to allocated memory
    return heap_addr;
  }
  // (size > act_half_heap_size)
	// if allocation bit set (lowest bit 0x01)
  if ((array[m2a(left_mcb_addr)] & 0x01) != 0) {
		//	fail
    return 0;
  }
	//	if block size smaller than required
  if (*(short *)&array[m2a(left_mcb_addr)] < act_entire_heap_size) {
		//	fail
    return 0;
  }
	//	mark block as allocated
  *(short *)&array[m2a(left_mcb_addr)] = act_entire_heap_size | 0x01;
	//	return actual heap address 
  return (void *)(heap_top + (left_mcb_addr - mcb_top) * 16);
}

/*
 * _rfree is _kfree's helper function that is recursively called to
 * deallocate a space, using the buddy memory allocaiton algorithm.
 * Implement it by yourself in step 1.
 *
 * @param  mcb_addr that corresponds to a SRAM space to deallocate
 * @return the same as the mcb_addr argument in success, otherwise 0.
 */
int _rfree(int mcb_addr) {
  //  variable for mcb_addr size & allocation bits 
  short mcb_contents = *(short *)&array[m2a(mcb_addr)];
	//	identify current block's index relative to mcb_top/ start of mcb region
  int mcb_index = mcb_addr - mcb_top;
	//	identify number of mcb entries current block spans
	//  reverse ralloc conversion of MCB 2B entries into 32 heap bytes by /= them by 16 to get mcb entries
  short mcb_disp = (mcb_contents /= 16);
	//	undo previous division to get heap block size
  short my_size = (mcb_contents *= 16);

  // mcb_addr's used bit was cleared
  *(short *)&array[m2a(mcb_addr)] = mcb_contents;

  //  mcb_disp is measure of a block so dividie mcb_index by mcb_disp to get block #
	//	if resulting divisor is even, it is left block
  if ((mcb_index / mcb_disp) % 2 == 0) {
		//	check if right block is above mcb boundary
    if (mcb_addr + mcb_disp >= mcb_bot) {
			//	fail
      return 0; // my buddy is beyond mcb_bot!
    }
		//	read right block
    short mcb_buddy = *(short *)&array[m2a(mcb_addr + mcb_disp)];
    //	if allocation bit = 0/ block is free
		if ((mcb_buddy & 0x0001) == 0) {
			//	clear lower 5 bits and normalize size
      mcb_buddy = (mcb_buddy / 32) * 32;
			//	if block = same size as current (left) block can merge
      if (mcb_buddy == my_size) {
				//	clear block's MCB entry for merge 
        *(short *)&array[m2a(mcb_addr + mcb_disp)] = 0;
				//	double current block size to merge
        my_size *= 2;
				//	store new size in current mcb_addr
        *(short *)&array[m2a(mcb_addr)] = my_size;
				//	recursively merge upward
        return _rfree(mcb_addr);
      }
    }
		//	otherwise is right block
  } else {
		//	check if left block is below mcb boundary
    if (mcb_addr - mcb_disp < mcb_top) {
			//	fail
      return 0; // my buddy is below mcb_top!
    }
		//	read left block
    short mcb_buddy = *(short *)&array[m2a(mcb_addr - mcb_disp)];
    //	if block free
		if ((mcb_buddy & 0x0001) == 0) {
			//	normalize block size
      mcb_buddy = (mcb_buddy / 32) * 32;
			//	if same size, can merge
      if (mcb_buddy == my_size) {
				//	clear current block entry to merge current (right) block into left
        *(short *)&array[m2a(mcb_addr)] = 0;
				//	merge by doubling size
        my_size *= 2;
				//	store new size in left block
        *(short *)&array[m2a(mcb_addr - mcb_disp)] = my_size;
				//	recursively merge upward
        return _rfree(mcb_addr - mcb_disp);
      }
    }
  }
	// if no merge, return this block's mcb_addr
  return mcb_addr;
}

/*
 * Initializes MCB entries. In step 2's assembly coding, this routine must
 * be called from Reset_Handler in startup_TM4C129.s before you invoke
 * driver.c's main( ).
 */
void _kinit() {
  //  For each space in heap memory region
  for (int i = 0x20001000; i < 0x20005000; i++) {
    // clear/ set to 0
		array[m2a(i)] = 0;
  }
	//	initialize first mcb_addr to represent entire heap block by setting it to max_size/ 0x4000
  *(short *)&array[m2a(mcb_top)] = max_size;
	//	for each remaining mcb_addresses
	//	iterate by entry/ 2B
  for (int i = 0x20006802; i < 0x20006C00; i += 2) {
    //	clear first byte of address
		array[m2a(i)] = 0;
		//	clear second byte of address
    array[m2a(i + 1)] = 0;
  }
}

/*
 * Step 2 should call _kalloc from SVC_Handler.
 *
 * @param  the size of a requested memory space
 * @return a pointer to the allocated space
 */
void *_kalloc(int size) { return _ralloc(size, mcb_top, mcb_bot); }

/*
 * Step 2 should call _kfree from SVC_Handler.
 *
 * @param  a pointer to the memory space to be deallocated.
 * @return the address of this deallocated space.
 */
void *_kfree(void *ptr) {
  //  Cast ptr into int
  int addr = (int)ptr;
	//	check if addr is within heap range
  if (addr < heap_top || addr > heap_bot) {
		// if not, fail
    return NULL;
  }
	//	convert addr to mcb form 
	//	heap -> mcb conversion, get address relative to heap, divide by 16, add mcb_top for offset
  int mcb_addr = mcb_top + (addr - heap_top) / 16;
	//	call rfree to clear last five bits of each including allocation bit
	//	and to attempt merges
	//	if 0 merging failed because boundary issues
  if (_rfree(mcb_addr) == 0) {
		//	fail
    return NULL;
  }
	//	return original pointer (now free'd)
  return ptr;
}

/*
 * _malloc should be implemented in stdlib.s in step 2.
 * _kalloc must be invoked through SVC in step 2.
 *
 * @param  the size of a requested memory space
 * @return a pointer to the allocated space
 */
void *_malloc(int size) {
  assert(size >= min_size);
  static int init = 0;
  if (init == 0) {
    init = 1;
    _kinit();
  }
  return _kalloc(size);
}

/*
 * _free should be implemented in stdlib.s in step 2.
 * _kfree must be invoked through SVC in step 2.
 *
 * @param  a pointer to the memory space to be deallocated.
 * @return the address of this deallocated space.
 */
void *_free(void *ptr) { return _kfree(ptr); }
