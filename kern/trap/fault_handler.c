/*
 * fault_handler.c
 *
 *  Created on: Oct 12, 2022
 *      Author: HP
 */

#include "trap.h"
#include <kern/proc/user_environment.h>
#include <kern/cpu/sched.h>
#include <kern/cpu/cpu.h>
#include <kern/disk/pagefile_manager.h>
#include <kern/mem/memory_manager.h>
#include <kern/mem/kheap.h>

//2014 Test Free(): Set it to bypass the PAGE FAULT on an instruction with this length and continue executing the next one
// 0 means don't bypass the PAGE FAULT
uint8 bypassInstrLength = 0;

//===============================
// REPLACEMENT STRATEGIES
//===============================
//2020
void setPageReplacmentAlgorithmLRU(int LRU_TYPE) {
	assert(LRU_TYPE == PG_REP_LRU_TIME_APPROX || LRU_TYPE == PG_REP_LRU_LISTS_APPROX);
	_PageRepAlgoType = LRU_TYPE;
}
void setPageReplacmentAlgorithmCLOCK() {
	_PageRepAlgoType = PG_REP_CLOCK;
}
void setPageReplacmentAlgorithmFIFO() {
	_PageRepAlgoType = PG_REP_FIFO;
}
void setPageReplacmentAlgorithmModifiedCLOCK() {
	_PageRepAlgoType = PG_REP_MODIFIEDCLOCK;
}
/*2018*/void setPageReplacmentAlgorithmDynamicLocal() {
	_PageRepAlgoType = PG_REP_DYNAMIC_LOCAL;
}
/*2021*/void setPageReplacmentAlgorithmNchanceCLOCK(int PageWSMaxSweeps) {
	_PageRepAlgoType = PG_REP_NchanceCLOCK;
	page_WS_max_sweeps = PageWSMaxSweeps;
}
/*2024*/void setFASTNchanceCLOCK(bool fast) {
	FASTNchanceCLOCK = fast;
}
;
/*2025*/void setPageReplacmentAlgorithmOPTIMAL() {
	_PageRepAlgoType = PG_REP_OPTIMAL;
}
;

//2020
uint32 isPageReplacmentAlgorithmLRU(int LRU_TYPE) {
	return _PageRepAlgoType == LRU_TYPE ? 1 : 0;
}
uint32 isPageReplacmentAlgorithmCLOCK() {
	if (_PageRepAlgoType == PG_REP_CLOCK)
		return 1;
	return 0;
}
uint32 isPageReplacmentAlgorithmFIFO() {
	if (_PageRepAlgoType == PG_REP_FIFO)
		return 1;
	return 0;
}
uint32 isPageReplacmentAlgorithmModifiedCLOCK() {
	if (_PageRepAlgoType == PG_REP_MODIFIEDCLOCK)
		return 1;
	return 0;
}
/*2018*/uint32 isPageReplacmentAlgorithmDynamicLocal() {
	if (_PageRepAlgoType == PG_REP_DYNAMIC_LOCAL)
		return 1;
	return 0;
}
/*2021*/uint32 isPageReplacmentAlgorithmNchanceCLOCK() {
	if (_PageRepAlgoType == PG_REP_NchanceCLOCK)
		return 1;
	return 0;
}
/*2021*/uint32 isPageReplacmentAlgorithmOPTIMAL() {
	if (_PageRepAlgoType == PG_REP_OPTIMAL)
		return 1;
	return 0;
}

//===============================
// PAGE BUFFERING
//===============================
void enableModifiedBuffer(uint32 enableIt) {
	_EnableModifiedBuffer = enableIt;
}
uint8 isModifiedBufferEnabled() {
	return _EnableModifiedBuffer;
}

void enableBuffering(uint32 enableIt) {
	_EnableBuffering = enableIt;
}
uint8 isBufferingEnabled() {
	return _EnableBuffering;
}

void setModifiedBufferLength(uint32 length) {
	_ModifiedBufferLength = length;
}
uint32 getModifiedBufferLength() {
	return _ModifiedBufferLength;
}

//===============================
// FAULT HANDLERS
//===============================

//==================
// [0] INIT HANDLER:
//==================
void fault_handler_init() {
	//setPageReplacmentAlgorithmLRU(PG_REP_LRU_TIME_APPROX);
	//setPageReplacmentAlgorithmOPTIMAL();
	setPageReplacmentAlgorithmCLOCK();
	//setPageReplacmentAlgorithmModifiedCLOCK();
	enableBuffering(0);
	enableModifiedBuffer(0);
	setModifiedBufferLength(1000);
}
//==================
// [1] MAIN HANDLER:
//==================
/*2022*/
uint32 last_eip = 0;
uint32 before_last_eip = 0;
uint32 last_fault_va = 0;
uint32 before_last_fault_va = 0;
int8 num_repeated_fault = 0;
extern uint32 sys_calculate_free_frames();

struct Env* last_faulted_env = NULL;
void fault_handler(struct Trapframe *tf) {
#if USE_KHEAP
	/******************************************************/
	// Read processor's CR2 register to find the faulting address
	uint32 fault_va = rcr2();
	//cprintf("************Faulted VA = %x************\n", fault_va);
	//	print_trapframe(tf);
	/******************************************************/

	//If same fault va for 3 times, then panic
	//UPDATE: 3 FAULTS MUST come from the same environment (or the kernel)
	struct Env* cur_env = get_cpu_proc();
	if (last_fault_va == fault_va && last_faulted_env == cur_env) {
		num_repeated_fault++;
		if (num_repeated_fault == 3) {
			print_trapframe(tf);
			panic(
					"Failed to handle fault! fault @ at va = %x from eip = %x causes va (%x) to be faulted for 3 successive times\n",
					before_last_fault_va, before_last_eip, fault_va);
		}
	} else {
		before_last_fault_va = last_fault_va;
		before_last_eip = last_eip;
		num_repeated_fault = 0;
	}
	last_eip = (uint32) tf->tf_eip;
	last_fault_va = fault_va;
	last_faulted_env = cur_env;
	/******************************************************/
	//2017: Check stack overflow for Kernel
	int userTrap = 0;
	if ((tf->tf_cs & 3) == 3) {
		userTrap = 1;
	}
	if (!userTrap) {
		struct cpu* c = mycpu();

		if (cur_env
				&& fault_va
						>= (uint32) cur_env->kstack&& fault_va < (uint32)cur_env->kstack + PAGE_SIZE)
			panic("User Kernel Stack: overflow exception!");
		else if (fault_va
				>= (uint32) c->stack&& fault_va < (uint32)c->stack + PAGE_SIZE)
			panic("Sched Kernel Stack of CPU #%d: overflow exception!",
					c - CPUS);
#if USE_KHEAP
		if (fault_va >= KERNEL_HEAP_MAX)
			panic("Kernel: heap overflow exception!");
#endif
	}
	//2017: Check stack underflow for User
	else {
		//cprintf("trap from USER\n");
		if (fault_va >= USTACKTOP && fault_va < USER_TOP)
			panic("User: stack underflow exception!");
	}

	//get a pointer to the environment that caused the fault at runtime
	//cprintf("curenv = %x\n", curenv);
	struct Env* faulted_env = cur_env;
	if (faulted_env == NULL) {
		cprintf("\nFaulted VA = %x\n", fault_va);
		print_trapframe(tf);
		panic("faulted env == NULL!");
	}
	//check the faulted address, is it a table or not ?
	//If the directory entry of the faulted address is NOT PRESENT then
	if ((faulted_env->env_page_directory[PDX(fault_va)] & PERM_PRESENT)
			!= PERM_PRESENT) {
		faulted_env->tableFaultsCounter++;
		table_fault_handler(faulted_env, fault_va);
	} else {
		if (userTrap) {
			//============================================================================================
			//TODO: [PROJECT'25.GM#3] FAULT HANDLER I - #2 Check for invalid pointers
			//(e.g. pointing to unmarked user heap page, kernel or wrong access rights),
			//your code is here
			//check if va is outside of the user's reach
			if (fault_va >= USER_LIMIT) {
				cprintf(
						"[%s] Invalid access: user tried to access space outside its limit at va=%x\n",
						faulted_env->prog_name, fault_va);
				env_exit();
			}
			//kernel address
			//user trying to access a kernel va
			if (fault_va >= KERNEL_BASE) {
				cprintf(
						"[%s] Invalid access: user tried to access kernel space at va=%x\n",
						faulted_env->prog_name, fault_va);
				env_exit();
			}

			uint32* pageTable;
			get_page_table(cur_env->env_page_directory, fault_va, &pageTable);
			int permissions = pt_get_page_permissions(
					cur_env->env_page_directory, fault_va);


			// Pointing to unmarked page in user heap
			// Pages felheap range lazem el PERM_UHPAGE tekon set
			if (fault_va >= USER_HEAP_START && fault_va < USER_HEAP_MAX) {
				uint32* ptr_page_table = NULL;
				struct FrameInfo* frame_info = get_frame_info(
						faulted_env->env_page_directory, fault_va,
						&ptr_page_table);

				// If page table exists, check the entry
				if (ptr_page_table != NULL) {
					uint32 pte = ptr_page_table[PTX(fault_va)];

					// If the page entry doesn't have PERM_UHPAGE, it's unmarked and invalid
					if (!(pte & PERM_UHPAGE)) {
						cprintf(
								"[%s] Invalid access: unmarked user heap page at va=%x\n",
								faulted_env->prog_name, fault_va);
						env_exit();
					}
				}

			}

			//gets the page permissions for the va
			int perms = pt_get_page_permissions(faulted_env->env_page_directory,
					fault_va);

			// checks for read only permissions violation
			// Trying to write in a read only page
			if (perms != -1 && (perms & PERM_PRESENT)
					&& !(perms & PERM_WRITEABLE)) {
				cprintf(
						"[%s] Invalid access: attempt to write to read-only page at va=%x\n",
						faulted_env->prog_name, fault_va);
				env_exit();
			}

		}
		/*2022: Check if fault due to Access Rights */
		int perms = pt_get_page_permissions(faulted_env->env_page_directory,
				fault_va);
		if (perms & PERM_PRESENT)
			panic ("Page @va=%x is exist! page fault due to violation of ACCESS RIGHTS\n", fault_va);
		/*============================================================================================*/

		// we have normal page fault =============================================================
		faulted_env->pageFaultsCounter++;

//				cprintf("[%08s] user PAGE fault va %08x\n", faulted_env->prog_name, fault_va);
//				cprintf("\nPage working set BEFORE fault handler...\n");
//				env_page_ws_print(faulted_env);
		//int ffb = sys_calculate_free_frames();

		if (isBufferingEnabled()) {
			__page_fault_handler_with_buffering(faulted_env, fault_va);
		} else {
			page_fault_handler(faulted_env, fault_va);
		}
	}

	//		cprintf("\nPage working set AFTER fault handler...\n");
	//		env_page_ws_print(faulted_env);
	//		int ffa = sys_calculate_free_frames();
	//		cprintf("fault handling @%x: difference in free frames (after - before = %d)\n", fault_va, ffa - ffb);

	/*************************************************************/
	//Refresh the TLB cache
	tlbflush();
	/*************************************************************/

#else
    panic("needs USE KHEAP");
#endif
}

//=========================
// [2] TABLE FAULT HANDLER:
//=========================
void table_fault_handler(struct Env * curenv, uint32 fault_va) {
	//panic("table_fault_handler() is not implemented yet...!!");
	//Check if it's a stack page
	uint32* ptr_table;
#if USE_KHEAP
	{
		ptr_table = create_page_table(curenv->env_page_directory,
				(uint32) fault_va);
	}
#else
	{
		__static_cpt(curenv->env_page_directory, (uint32)fault_va, &ptr_table);
	}
#endif
}

//=========================
// [3] PAGE FAULT HANDLER:
//=========================
/* Calculate the number of page faults according th the OPTIMAL replacement strategy
 * Given:
 * 	1. Initial Working Set List (that the process started with)
 * 	2. Max Working Set Size
 * 	3. Page References List (contains the stream of referenced VAs till the process finished)
 *
 * 	IMPORTANT: This function SHOULD NOT change any of the given lists
 */
int get_optimal_num_faults(struct WS_List *initWorkingSet, int maxWSSize,struct PageRef_List *pageReferences)
{
#if USE_KHEAP
	int num_of_faults = 0;

	// ana hena mehtaga kmalloc 3ashan ana 3aiza a3mel array of size elmaxwssize da haga dynamic fi elrun time
	//fa mesh hinf3 a3mlha array static fa lazem a allocate it dynamically fa bel kmalloc bs elfekra kman
	//ene bhgz haga temporary bs 3ashan acopy fiha elelements ely fi elinitial working set
	//rfa 3ashan keda lazem fi elakher a free it 3ashan mesh hstkhdmha tany
	uint32 *new_ws = (uint32*)kmalloc(sizeof(uint32) * maxWSSize);
	if (new_ws == NULL)
		panic("Failed to allocate memory for optimal simulation");

	int new_ws_size = 0;

	// mehtaga acopy elinitial working set fi el ws 3ashan ashtghal biha w mghirsh haga fi elinitial
	struct WorkingSetElement *ws_elem;
	LIST_FOREACH(ws_elem, initWorkingSet) {
		if (new_ws_size < maxWSSize) {
			new_ws[new_ws_size++] = ws_elem->virtual_address;
		}
	}

	//h iterate ala kol refernce ande ana gm3to mn el optimal algorithm w ashofo
	struct PageRefElement *refrence_elements;
	LIST_FOREACH(refrence_elements, pageReferences) {
		uint32 refrence_val= refrence_elements->virtual_address;

		//  bcheck lw hia mawgoda fi elws wla laa
		int found = 0;
		for (int i = 0; i < new_ws_size; i++) {
			if (new_ws[i] == refrence_val) {
				found = 1;
				break;
			}
		}

		//lw hia mawgoda ybaa keda dih hit fa mesh mehtagaha w hkml aade
		if (found)
			continue;
       // lw hia mesh mawgoda fa keda fault
		if(!found){
		num_of_faults++;

		 // fa awel haga hashouf el ws full wla laa lw hia laa fa h add fiha el
		  if (new_ws_size < maxWSSize) {
			new_ws[new_ws_size++] = refrence_val;
			continue;
		  }
		  else{
		  // lw hia full baa fa hbd2 ashouf meen elvictim ely ande 3ashan akhrgo
		   int victim = -1;
		   int farthest_element_distance = -1;

		    for (int i = 0; i < new_ws_size; i++) {
			// Find next use of kol element 3ashan a3rf ashouf meen elfarthest
			int distance = 0;
			int found_next = 0;
			struct PageRefElement *next = LIST_NEXT(refrence_elements);

			  while (next != NULL) {
				distance++;
				if (next->virtual_address == new_ws[i]) {
					found_next = 1;
					break;
				  }
				//then h chek elelement ely baado
				next = LIST_NEXT(next);
			   }

			  //lw la2eet eno khalas mesh used tany fa hibaa howa elvictim bta3e
			  if (!found_next) {
				victim = i;
				break;
			   }

			  // kol mara htcheck lw fih farthest element gdeed
			  if (distance > farthest_element_distance) {
				farthest_element_distance = distance;
				victim = i;
			   }
		    }


		 // Replace victim
		  if (victim != -1) {
			new_ws[victim] = refrence_val;
		  }
		}
	 }

	}
	 kfree(new_ws);
	return num_of_faults;

#else
    panic("needs USE KHEAP");
#endif
}
void page_fault_handler(struct Env * faulted_env, uint32 fault_va)
{
#if USE_KHEAP

	if (isPageReplacmentAlgorithmOPTIMAL())
	{
	    //TODO: [PROJECT'25.IM#1] FAULT HANDLER II - #1 Optimal Reference Stream
	    uint32 fault_va_page = ROUNDDOWN(fault_va, PAGE_SIZE);

	    //Initialize ActiveList on first fault (copy initial_ws to active_list)
	    if (LIST_SIZE(&(faulted_env->ActiveList)) == 0 && LIST_SIZE(&(faulted_env->page_WS_list)) > 0) {
	        struct WorkingSetElement *WSElement;
	      // b iterate over el working set el source w acopy mnha fi el active list
	        LIST_FOREACH(WSElement, &(faulted_env->page_WS_list)) {
	            struct WorkingSetElement* copy_elem = env_page_ws_list_create_element(faulted_env, WSElement->virtual_address);
	            if (copy_elem == NULL)
	                panic("Failed to copy WS element to ActiveList");
	            LIST_INSERT_TAIL(&(faulted_env->ActiveList), copy_elem);
	        }
	    }

	    // [2] Check if faulted page is in memory
	    uint32* ptr_page_table = NULL;
	    struct FrameInfo* frame_info = get_frame_info(faulted_env->env_page_directory,
	                                                   fault_va_page, &ptr_page_table);

	    if (frame_info != NULL) {
	        // Page already in memory, just set present bit
	        pt_set_page_permissions(faulted_env->env_page_directory,
	                               fault_va_page, PERM_PRESENT, 0);
	        tlb_invalidate(faulted_env->env_page_directory, (void*)fault_va_page);
	    } else {
	        // Page not in memory, read it from disk
	        struct FrameInfo* new_frame = NULL;
	        int alloc_ret = allocate_frame(&new_frame);
	        if (alloc_ret != 0 || new_frame == NULL)
	            panic("allocation failed");

	        int map_ret = map_frame(faulted_env->env_page_directory, new_frame,
	                               fault_va_page, PERM_USER | PERM_WRITEABLE | PERM_PRESENT);
	        if (map_ret < 0) {
	            free_frame(new_frame);
	            panic("mapping failed");
	        }

	        int read_ret = pf_read_env_page(faulted_env, (void*)fault_va_page);
	        if (read_ret == E_PAGE_NOT_EXIST_IN_PF) {
	            int is_stack = (fault_va_page >= USTACKBOTTOM && fault_va_page < USTACKTOP);
	            int is_heap = (fault_va_page >= USER_HEAP_START && fault_va_page < USER_HEAP_MAX);

	            if (is_stack || is_heap) {
	                memset((void*)fault_va_page, 0, PAGE_SIZE);
	            } else {
	                env_exit();
	            }
	        }

	        tlb_invalidate(faulted_env->env_page_directory, (void*)fault_va_page);
	    }

	    // [3] Check if faulted page is in the Active WS
	    struct WorkingSetElement *WSElement;
	    uint32 found_in_active_WS = 0;
	    LIST_FOREACH(WSElement, &(faulted_env->ActiveList)) {
	        if(fault_va_page == WSElement->virtual_address) {
	            found_in_active_WS = 1;
	            break;
	        }
	    }

	    //if found mesh h3mel haga hata mesh hreturn hata hkml aade
	    if (found_in_active_WS) {

	    } else {
	        // not in active ws
	        if (LIST_SIZE(&(faulted_env->ActiveList)) >= faulted_env->page_WS_max_size) {
	            // Active WS is FULL: reset present bit of all pages & delete them
	            struct WorkingSetElement *active_elem;
	            LIST_FOREACH(active_elem, &(faulted_env->ActiveList)) {
	                // Reset present bit
	                pt_set_page_permissions(faulted_env->env_page_directory,
	                                       active_elem->virtual_address, 0, PERM_PRESENT);
	                tlb_invalidate(faulted_env->env_page_directory, (void*)active_elem->virtual_address);
	            }

	            // Delete all pages from Active WS
	            while (!LIST_EMPTY(&(faulted_env->ActiveList))) {
	                struct WorkingSetElement *elem = LIST_FIRST(&(faulted_env->ActiveList));
	                LIST_REMOVE(&(faulted_env->ActiveList), elem);
	            }
	        }

	        // [4] Add the faulted page to the Active WS
	        struct WorkingSetElement* new_ws_elem = env_page_ws_list_create_element(faulted_env, fault_va_page);
	        if (new_ws_elem == NULL)
	            panic("Failed to create Active WS element");
	        LIST_INSERT_TAIL(&(faulted_env->ActiveList), new_ws_elem);
	    }

	    // [5] Add faulted page to the end of the reference stream list
	    struct PageRefElement* new_fault_ref = (struct PageRefElement*)kmalloc(sizeof(struct PageRefElement));
	    if (new_fault_ref == NULL)
	        panic("Cannot allocate reference stream element");
	    new_fault_ref->virtual_address = fault_va_page;
	    LIST_INSERT_TAIL(&(faulted_env->referenceStreamList), new_fault_ref);
	}

	else
	{
		struct WorkingSetElement *victimWSElement = NULL;
		uint32 wsSize = LIST_SIZE(&(faulted_env->page_WS_list));
		if(wsSize < (faulted_env->page_WS_max_size))
		{
			//TODO: [PROJECT'25.GM#3] FAULT HANDLER I - #3 placement
			//Your code is here
			//Comment the following line
			//panic("page_fault_handler().PLACEMENT is not implemented yet...!!");
			// ===== ROTATE LIST SO CLOCK POSITION IS AT HEAD =====
			    if (faulted_env->page_last_WS_element != NULL &&
			        faulted_env->page_last_WS_element != LIST_FIRST(&(faulted_env->page_WS_list))) {

			        // Move all elements before clock to the end
			        struct WorkingSetElement *elem;
			        while (LIST_FIRST(&(faulted_env->page_WS_list)) != faulted_env->page_last_WS_element) {
			            elem = LIST_FIRST(&(faulted_env->page_WS_list));
			            LIST_REMOVE(&(faulted_env->page_WS_list), elem);
			            LIST_INSERT_TAIL(&(faulted_env->page_WS_list), elem);
			        }
			    }




			//Allocate a new frame
			struct FrameInfo *new_frame = NULL;
			int ret= allocate_frame(&new_frame);

			if (ret != 0 || new_frame == NULL) {
				panic("page_fault_handler: Failed to allocate frame");
			}

			//elpage elfeeha elfault bagebha mn rundown of elfault addr nafso
			uint32 page_fault_va = ROUNDDOWN(fault_va, PAGE_SIZE);
	//       cprintf("page va etgab \n");
			//Map the frame to va
			ret = map_frame(faulted_env->env_page_directory, new_frame,
					page_fault_va, PERM_USER | PERM_WRITEABLE | PERM_PRESENT);

			if (ret != 0) {
				free_frame(new_frame);
				panic("page_fault_handler: Failed to map frame");
			}
	//        cprintf("address returned tmm , va mapped \n");
			//read from page file
			ret = pf_read_env_page(faulted_env, (void*) page_fault_va);

	        int stack_page=(page_fault_va >= USTACKBOTTOM && page_fault_va < USTACKTOP);
	        int heap_page=(page_fault_va >= USER_HEAP_START&& page_fault_va < USER_HEAP_MAX);

			if (ret == E_PAGE_NOT_EXIST_IN_PF) {
				// law heap aw stack tmm (dynamically allocated) else reject and exit
				if (!(stack_page||heap_page))
				 {


					env_exit();
				}
			}
	//       cprintf("page f heap/stack \n");
			// Update working set
	#if USE_KHEAP
			 struct WorkingSetElement* new_wse = env_page_ws_list_create_element(
			                faulted_env, page_fault_va);

			    // Always insert at TAIL during placement
			    LIST_INSERT_TAIL(&(faulted_env->page_WS_list), new_wse);

			    // Update clock hand when WS becomes full
			    if (LIST_SIZE(&(faulted_env->page_WS_list)) == faulted_env->page_WS_max_size) {
			        // WS just became full - keep clock hand where it was
			        // (don't change it to FIRST)
			        if (faulted_env->page_last_WS_element == NULL) {
			            faulted_env->page_last_WS_element = LIST_FIRST(&(faulted_env->page_WS_list));
			        }
			    }

	#else
	// Non-kheap implementation
	int iWS = faulted_env->page_last_WS_index;
	env_page_ws_set_entry(faulted_env, iWS, page_fault_va);

	// Move circular pointer
	faulted_env->page_last_WS_index =
	        (iWS + 1) % faulted_env->page_WS_max_size;

	#endif
		}
		else
		{
			if (isPageReplacmentAlgorithmCLOCK())
			{
			//TODO: [PROJECT'25.IM#1] FAULT HANDLER II - #3 Clock Replacement
			//Your code is here
			struct WorkingSetElement *currElement;
			fault_va = ROUNDDOWN(fault_va, PAGE_SIZE);
			//bagyb akher element et3mlo insert w abda' byh lw null babda' mn first
			if (faulted_env->page_last_WS_element == NULL){
				currElement = LIST_FIRST(&faulted_env->page_WS_list);
			}
			else {
				currElement = faulted_env->page_last_WS_element;
			}
			//loop lhad ma ala'y el victim
			while(1){
				//hashtaghal 3la el prem_used bit hardware
				uint32 *ptr_page_table=NULL;
				get_frame_info(faulted_env->env_page_directory , currElement->virtual_address , &ptr_page_table);
				//keda ana gebt el permissions bta3t el address ely ana wa2f 3ando
				uint32 pte=ptr_page_table[PTX(currElement->virtual_address)];
				//lw el used bit = 1
				if(pte & PERM_USED){
					//hadelo second chance w ha7ot el used bit=0
					pt_set_page_permissions(faulted_env->env_page_directory , currElement->virtual_address , 0 ,PERM_USED);
					currElement=LIST_NEXT(currElement);
					// lw el pointer b null barga3 lel first element
					if(currElement == NULL){
						currElement = LIST_FIRST(&faulted_env->page_WS_list);
					}
				}
				else{
					//used bit=0 keda da el victim bta3y
					break;
				}
		  }
			//hageb el page table entry mn el virtual address 3alashan a check
			// el modified bit
			uint32 vadd = currElement->virtual_address;
			uint32 *ptr_page_table = NULL;
			//bageeb el frame bta3 el victim mn el page directory bta3 el env
			struct FrameInfo *victim_frame = get_frame_info(faulted_env->env_page_directory , vadd , &ptr_page_table);
			//bageeb el permissions
			uint32 table_entry = ptr_page_table[PTX(vadd)];
			//if modified lazem ahoto 3al disk abl ma atla3 el victim
			if (table_entry & PERM_MODIFIED){
			//given function bt write el modified frame w bt clear el modified bit tany
				pf_update_env_page(faulted_env , vadd , victim_frame);
			}
			//bashelo mn el pd
			unmap_frame(faulted_env->env_page_directory , vadd);
			//currElement->virtual_address = fault_va;
			//currElement->sweeps_counter = 1;
			 // Map the victim's frame to the new faulted address
			struct FrameInfo_List free_frame_list;
			LIST_REMOVE(&MemFrameLists.free_frame_list, victim_frame);
			int ret = map_frame(faulted_env->env_page_directory,victim_frame,fault_va,
						                       PERM_USER | PERM_WRITEABLE | PERM_PRESENT);

			 if (ret != 0) {
				panic("page_fault_handler: Failed to map frame during replacement");
			}

			 // Read the page from page file
			 ret = pf_read_env_page(faulted_env, (void*)fault_va);

			// Check if it's a stack or heap page
			int stack_page = (fault_va >= USTACKBOTTOM && fault_va < USTACKTOP);
			int heap_page = (fault_va >= USER_HEAP_START && fault_va < USER_HEAP_MAX);

			 if (ret == E_PAGE_NOT_EXIST_IN_PF) {
				 if (stack_page || heap_page) {
					memset((void*)fault_va, 0, PAGE_SIZE);
				 }
				 else {
					cprintf("[%s] Invalid page access at va=%x\n", faulted_env->prog_name, fault_va);
					env_exit();
				 }
			}
           // Update the working set element with new virtual address
			currElement->virtual_address = fault_va;

			// Move clock hand to next position for next replacement
			faulted_env->page_last_WS_element = LIST_NEXT(currElement);
			 if (faulted_env->page_last_WS_element == NULL) {
				 // Wrap around
				faulted_env->page_last_WS_element = LIST_FIRST(&(faulted_env->page_WS_list));
			}
			}

			else if (isPageReplacmentAlgorithmLRU(PG_REP_LRU_TIME_APPROX))
			{
			//TODO: [PROJECT'25.IM#6] FAULT HANDLER II - #2 LRU Aging Replacement
			//Your code is here
			//Comment the following line
			//panic("page_fault_handler().REPLACEMENT is not implemented yet...!!");

			// Find the page with the minimum age counter->victim
			struct WorkingSetElement* victim = NULL;
			//32 bit counter for each page
			uint32 min_age = 0xFFFFFFFF;

			struct WorkingSetElement* cur_element;

			// ba loop over el ws 3alashan atala3 elvictim (page with the lowest counter)
			LIST_FOREACH_SAFE(cur_element, &(faulted_env->page_WS_list), WorkingSetElement)
			{

				if (cur_element->time_stamp < min_age)
				{
					min_age = cur_element->time_stamp;
					victim = cur_element;
				}
			}

			if (victim == NULL)
			{
				panic("LRU: Could not find victim page");
			}

			//get victim va
			uint32 victim_va = victim->virtual_address;

			// get victim page table entry
			uint32* ptr_v_page_table = NULL;

			struct FrameInfo* victim_frame = get_frame_info(faulted_env->env_page_directory, victim_va, &ptr_v_page_table);

			if (victim_frame == NULL)
			{
				panic("LRU: Victim frame is NULL");
			}

			// Check if the victim page is modified
			uint32 pte = ptr_v_page_table[PTX(victim_va)];

			if (pte & PERM_MODIFIED)
			{

				// Write modified page back to page file
				int ret = pf_update_env_page(faulted_env, victim_va, victim_frame);

				if (ret != 0)
				{
					panic("LRU: Failed to write page to disk");
				}
			}

			// unmap the victim page
			unmap_frame(faulted_env->env_page_directory, victim_va);

			// allocate w map page gedeeda lel faulted address
			struct FrameInfo* new_f_frame = NULL;
			int ret = allocate_frame(&new_f_frame);

			if (ret != 0 || new_f_frame == NULL)
			{
				panic("LRU: Failed to allocate frame");
			}

			uint32 page_fault_va = ROUNDDOWN(fault_va, PAGE_SIZE);

			ret = map_frame(faulted_env->env_page_directory, new_f_frame, page_fault_va, PERM_USER | PERM_WRITEABLE | PERM_PRESENT);

			if (ret != 0)
			{
				free_frame(new_f_frame);
				panic("LRU: Failed to map frame");
			}

			// read the faulted page from page file
			ret = pf_read_env_page(faulted_env, (void*)page_fault_va);

			int stack_page = (page_fault_va >= USTACKBOTTOM && page_fault_va < USTACKTOP);
			int heap_page = (page_fault_va >= USER_HEAP_START && page_fault_va < USER_HEAP_MAX);

			if (ret == E_PAGE_NOT_EXIST_IN_PF)
			{
				if (!(stack_page || heap_page))
				{
					cprintf("[%s] Invalid page access at va=%x\n", faulted_env->prog_name, page_fault_va);
					env_exit();
				}
			}

			// remove victim from the list
			LIST_REMOVE(&(faulted_env->page_WS_list), victim);

			// update victim element with new page fault va
			victim->virtual_address = page_fault_va;
			victim->time_stamp = 0;

			// insert victim at tail to maintain FIFO order
			LIST_INSERT_TAIL(&(faulted_env->page_WS_list), victim);

			// page_last_WS_element should always point to the head when full
			faulted_env->page_last_WS_element = LIST_FIRST(&(faulted_env->page_WS_list));
		}


		else if (isPageReplacmentAlgorithmModifiedCLOCK())
		{
			struct WorkingSetElement* victim = NULL;
			struct WorkingSetElement* start = faulted_env->page_last_WS_element;

			fault_va = ROUNDDOWN(fault_va, PAGE_SIZE);

			// Start from page_last_WS_element or from head if NULL
			if (start == NULL)
			{
				start = LIST_FIRST(&(faulted_env->page_WS_list));
			}

			struct WorkingSetElement* current = start;

			int try = 1;

			 while (victim == NULL)
			 {
				uint32 va = current->virtual_address;

				// Get page table entry
				uint32* ptr_page_table = NULL;
				get_frame_info(faulted_env->env_page_directory, va, &ptr_page_table);
				if (ptr_page_table == NULL)
				{
					panic("ModClock: Page table is NULL");
				}
			    // get page permissions
				uint32 pte = ptr_page_table[PTX(va)];
				uint32 u_bit = (pte & PERM_USED) ? 1 : 0;
				uint32 m_bit = (pte & PERM_MODIFIED) ? 1 : 0;

				if (try == 1)
				{
					//check for 0,0-> best candidate
					if (u_bit == 0 && m_bit == 0)
					{
						victim = current;
						break;
					}
				}
				else if (try == 2)
				{
					//check for u=0 , m=1
					if (u_bit == 0)
					{
						victim = current;
						break;
					}

				// along the way ay u_bit b 1 ba change it to 0
				pt_set_page_permissions(faulted_env->env_page_directory, va, 0, PERM_USED);
				}

				// move to the next element
				struct WorkingSetElement* next = LIST_NEXT(current);
				// law elnext b null barga3 tany l awel element
				if (next == NULL)
				{
					next = LIST_FIRST(&(faulted_env->page_WS_list));
				}

				current = next;

				// Check if we completed a full cycle
				if (current == start)
				{
					if (try== 1)
					{
						try= 2;  //(0,0) not found, move to pass 2
					}
					else if (try == 2)
					{
						try = 1;  // Cleared all used bits, go back to pass 1
					}
			    }
			 }

			 if (victim == NULL)
			 {
				panic("ModClock: Could not find victim page");
			 }

			uint32 victim_va = victim->virtual_address;
			// Get page table entry for victim
			uint32* ptr_page_table = NULL;
			struct FrameInfo* victim_frame = get_frame_info(
			faulted_env->env_page_directory, victim_va, &ptr_page_table);

			if (victim_frame == NULL)
			{
				panic("ModClock: Victim frame is NULL");
			}

			// Check if the victim page is modified
			uint32 pte = ptr_page_table[PTX(victim_va)];
			if (pte & PERM_MODIFIED)
			{
				// Write modified page back to page file
				int ret = pf_update_env_page(faulted_env, victim_va, victim_frame);
				if (ret != 0)
				{
					panic("ModClock: Failed to write page to disk");
				}
			}

			// Unmap the victim page
			unmap_frame(faulted_env->env_page_directory, victim_va);

			// reuse the victim's frame
			LIST_REMOVE(&MemFrameLists.free_frame_list, victim_frame);

			int ret = map_frame(faulted_env->env_page_directory, victim_frame, fault_va,PERM_USER | PERM_WRITEABLE | PERM_PRESENT);

			if (ret != 0)
			{
				panic("ModClock: Failed to map frame during replacement");
			}

			// Read the page from page file
			ret = pf_read_env_page(faulted_env, (void*)fault_va);

			// Check if it's a stack or heap page
			int stack_page = (fault_va >= USTACKBOTTOM && fault_va < USTACKTOP);
			int heap_page = (fault_va >= USER_HEAP_START && fault_va < USER_HEAP_MAX);

			if (ret == E_PAGE_NOT_EXIST_IN_PF)
			{
				if (stack_page || heap_page)
				{
					memset((void*)fault_va, 0, PAGE_SIZE);
				}
				else
				{
					cprintf("[%s] Invalid page access at va=%x\n",
					faulted_env->prog_name, fault_va);
					env_exit();
				}
			}

			// update the working set element with the new faulted va
			victim->virtual_address = fault_va;

			// move clock hand to the next position for next replacement
			faulted_env->page_last_WS_element = LIST_NEXT(victim);

			if (faulted_env->page_last_WS_element == NULL)
			{
				// Wrap around to the list's head
				faulted_env->page_last_WS_element = LIST_FIRST(&(faulted_env->page_WS_list));
			}
		  }
		}
	}
#endif
}


void __page_fault_handler_with_buffering(struct Env * curenv, uint32 fault_va) {
	panic("this function is not required...!!");
}
