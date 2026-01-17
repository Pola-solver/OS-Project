/*
 * chunk_operations.c
 *
 *  Created on: Oct 12, 2022
 *      Author: HP
 */

#include <kern/trap/fault_handler.h>
#include <kern/disk/pagefile_manager.h>
#include <kern/proc/user_environment.h>
#include "kheap.h"
#include "memory_manager.h"
#include <inc/queue.h>

//extern void inctst();

/******************************/
/*[1] RAM CHUNKS MANIPULATION */
/******************************/

//===============================
// 1) CUT-PASTE PAGES IN RAM:
//===============================
//This function should cut-paste the given number of pages from source_va to dest_va on the given page_directory
//	If the page table at any destination page in the range is not exist, it should create it
//	If ANY of the destination pages exists, deny the entire process and return -1. Otherwise, cut-paste the number of pages and return 0
//	ALL 12 permission bits of the destination should be TYPICAL to those of the source
//	The given addresses may be not aligned on 4 KB
int cut_paste_pages(uint32* page_directory, uint32 source_va, uint32 dest_va, uint32 num_of_pages)
{
	//TODO: PRACTICE: fill this function.
	//Comment the following line
	panic("cut_paste_pages() is not implemented yet...!!");
}

//===============================
// 2) COPY-PASTE RANGE IN RAM:
//===============================
//This function should copy-paste the given size from source_va to dest_va on the given page_directory
//	Ranges DO NOT overlapped.
//	If ANY of the destination pages exists with READ ONLY permission, deny the entire process and return -1.
//	If the page table at any destination page in the range is not exist, it should create it
//	If ANY of the destination pages doesn't exist, create it with the following permissions then copy.
//	Otherwise, just copy!
//		1. WRITABLE permission
//		2. USER/SUPERVISOR permission must be SAME as the one of the source
//	The given range(s) may be not aligned on 4 KB
int copy_paste_chunk(uint32* page_directory, uint32 source_va, uint32 dest_va, uint32 size)
{
	//TODO: PRACTICE: fill this function.
	//Comment the following line
	panic("copy_paste_chunk() is not implemented yet...!!");
}

//===============================
// 3) SHARE RANGE IN RAM:
//===============================
//This function should share the given size from source_va to dest_va on the given page_directory
//	Ranges DO NOT overlapped.
//	It should set the permissions of the second range by the given perms
//	If ANY of the destination pages exists, deny the entire process and return -1.
//	Otherwise, share the required range and return 0
//	During the share process:
//		1. If the page table at any destination page in the range is not exist, it should create it
//	The given range(s) may be not aligned on 4 KB
int share_chunk(uint32* page_directory, uint32 source_va,uint32 dest_va, uint32 size, uint32 perms)
{
	//TODO: PRACTICE: fill this function.
	//Comment the following line
	panic("share_chunk() is not implemented yet...!!");
}

//===============================
// 4) ALLOCATE CHUNK IN RAM:
//===============================
//This function should allocate the given virtual range [<va>, <va> + <size>) in the given address space  <page_directory> with the given permissions <perms>.
//	If ANY of the destination pages exists, deny the entire process and return -1. Otherwise, allocate the required range and return 0
//	If the page table at any destination page in the range is not exist, it should create it
//	Allocation should be aligned on page boundary. However, the given range may be not aligned.
int allocate_chunk(uint32* page_directory, uint32 va, uint32 size, uint32 perms)
{
	//TODO: PRACTICE: fill this function.
	//Comment the following line
	panic("allocate_chunk() is not implemented yet...!!");
}


//=====================================
// 5) CALCULATE FREE SPACE:
//=====================================
//It should count the number of free pages in the given range [va1, va2)
//(i.e. number of pages that are not mapped).
//Addresses may not be aligned on page boundaries
uint32 calculate_free_space(uint32* page_directory, uint32 sva, uint32 eva)
{
	//TODO: PRACTICE: fill this function.
	//Comment the following line
	panic("calculate_free_space() is not implemented yet...!!");
}

//=====================================
// 6) CALCULATE ALLOCATED SPACE:
//=====================================
void calculate_allocated_space(uint32* page_directory, uint32 sva, uint32 eva, uint32 *num_tables, uint32 *num_pages)
{
	//TODO: PRACTICE: fill this function.
	//Comment the following line
	panic("calculate_allocated_space() is not implemented yet...!!");
}

//=====================================
// 7) CALCULATE REQUIRED FRAMES IN RAM:
//=====================================
//This function should calculate the required number of pages for allocating and mapping the given range [start va, start va + size) (either for the pages themselves or for the page tables required for mapping)
//	Pages and/or page tables that are already exist in the range SHOULD NOT be counted.
//	The given range(s) may be not aligned on 4 KB
uint32 calculate_required_frames(uint32* page_directory, uint32 sva, uint32 size)
{
	//TODO: PRACTICE: fill this function.
	//Comment the following line
	panic("calculate_required_frames() is not implemented yet...!!");
}

//=================================================================================//
//===========================END RAM CHUNKS MANIPULATION ==========================//
//=================================================================================//

/*******************************/
/*[2] USER CHUNKS MANIPULATION */
/*******************************/

//======================================================
/// functions used for USER HEAP (malloc, free, ...)
//======================================================

//=====================================
/* DYNAMIC ALLOCATOR SYSTEM CALLS */
//=====================================
/*2024*/
void* sys_sbrk(int numOfPages)
{
	panic("not implemented function");
}

//=====================================
// 1) ALLOCATE USER MEMORY:
//=====================================
void allocate_user_mem(struct Env* e, uint32 virtual_address, uint32 size)
{
#if USE_KHEAP
	//Remove this line before start coding//
//		inctst();
//		return;


	virtual_address = ROUNDDOWN(virtual_address, PAGE_SIZE);

		uint32 endAddress = virtual_address + size;
		endAddress = ROUNDUP(endAddress, PAGE_SIZE);

		uint32 num_pages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
		for(int i=0; i<num_pages; i++){
			uint32 *ptr = NULL;
			int result = get_page_table(e->env_page_directory, virtual_address, &ptr);
			if(result == TABLE_NOT_EXIST){
				create_page_table(e->env_page_directory, virtual_address);
				get_page_table(e->env_page_directory, virtual_address, &ptr);
			}
			pt_set_page_permissions(e->env_page_directory, virtual_address, PERM_UHPAGE, 0);

			virtual_address += PAGE_SIZE;
		}
	//panic("allocate_user_mem() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}

//=====================================
// 2) FREE USER MEMORY:
//=====================================
void free_user_mem(struct Env* e, uint32 virtual_address, uint32 size)
{
#if USE_KHEAP
	//Remove this line before start coding//
//		inctst();
//		return;


	virtual_address = ROUNDDOWN(virtual_address, PAGE_SIZE);

			uint32 endAddress = virtual_address + size;
			endAddress = ROUNDUP(endAddress, PAGE_SIZE);

			uint32 num_pages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
			for(int i=0; i<num_pages; i++){
				uint32 *ptr = NULL;
				int page_table_result = get_page_table(e->env_page_directory, virtual_address, &ptr);
				if(page_table_result == TABLE_IN_MEMORY){
					pt_set_page_permissions(e->env_page_directory, virtual_address, 0, PERM_UHPAGE);
				}
				int read_result = pf_read_env_page(e,(void*)virtual_address);
				if(read_result!= E_PAGE_NOT_EXIST_IN_PF){
					pf_remove_env_page(e,virtual_address);
				}

				env_page_ws_invalidate(e,virtual_address);

				virtual_address += PAGE_SIZE;
			}
	//panic("free_user_mem() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}

//=====================================
// 4) FREE USER MEMORY (BUFFERING):
//=====================================
void __free_user_mem_with_buffering(struct Env* e, uint32 virtual_address, uint32 size)
{
	// your code is here, remove the panic and write your code
	panic("__free_user_mem_with_buffering() is not implemented yet...!!");
}

//=====================================
// 3) MOVE USER MEMORY:
//=====================================
void move_user_mem(struct Env* e, uint32 src_virtual_address, uint32 dst_virtual_address, uint32 size)
{ //dih btswitch lelkernel mode 3ashan tgeble elframes of the source and destination va lel user
	//bstkhdmha fi el realloc lma ba reallocated va be size gdeed fi mkan gdeed fa bhtag ene copy
	//eldata mn elold address lel new address then ana bfree elold address
	//fa b3mel keda ezay be ene already maaya eluser va fa bageeb mn elframes el physical address fi elkernel
	//mode then bageeb el virrtual address fi elkernel mode 3ashan ana hena shaghala fi elkernel mesh user
	if (e == NULL || size == 0)
	        return;

	uint32 old_address=ROUNDDOWN(src_virtual_address,PAGE_SIZE);
	uint32 new_address=ROUNDDOWN( dst_virtual_address,PAGE_SIZE);
	uint32 num_pages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;


	for(int i=0;i<num_pages;i++){
	uint32* old_address_ptr=NULL;
	uint32* new_address_ptr=NULL;
	uint32 old_va=old_address+i*PAGE_SIZE;
	uint32 new_va=new_address+i*PAGE_SIZE;

	 struct FrameInfo* old_address_frame= get_frame_info(e->env_page_directory, old_va, &old_address_ptr);
	 struct FrameInfo* new_address_frame= get_frame_info(e->env_page_directory, new_va, &new_address_ptr);
	 //3ashan ana fi eallocate user mem
	 if (new_address_frame == NULL)
	 {
	   allocate_frame(&new_address_frame);
	   map_frame(e->env_page_directory, new_address_frame,new_va, PERM_USER | PERM_WRITEABLE | PERM_PRESENT);
	  }

	  // If source unmapped (rare except guard pages) skip
	 if (old_address_frame == NULL)
	             continue;
	 //mehtaga awel haga aen ageeb el phys address bta3t elframes dih
	 uint32 old_phy_add = to_physical_address(old_address_frame);
	 uint32 new_phy_add = to_physical_address(new_address_frame);

	 // convert PA to kernel virtual so memcpy can use them
	 void* old_kernel_va =(void*) kheap_virtual_address(old_phy_add);
	 void* new_kernel_va = (void*)kheap_virtual_address(new_phy_add);


	 memcpy(new_kernel_va,old_kernel_va, PAGE_SIZE);
	}
	//panic("move_user_mem() is not implemented yet...!!");
}
//=================================================================================//
//========================== END USER CHUNKS MANIPULATION =========================//
//=================================================================================//

