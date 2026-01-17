#include <inc/lib.h>
#include <inc/queue.h>
#include <inc/memlayout.h>
#include <inc/dynamic_allocator.h>

#define MAX_USER_HEAP NPTENTRIES//3ashan kol page table leha 1024 entries fa da rakam realistic
struct uspinlock ulock;

struct UHEAP_REIGION{
	uint32 start;
	uint32 size;
	int allocated;
	int shared_id;
}uheap[MAX_USER_HEAP];

void initialization_of_uheap(){
#if USE_KHEAP
	static int is_intialized=0;//3ashan tfdl sabta
	if(is_intialized==1)return;
	for(int i=0;i<MAX_USER_HEAP;i++){
	 uheap[i].start=0;
	 uheap[i].size=0;
	 uheap[i].allocated=0;
	 uheap[i].shared_id=-1;//not found fi elawal baad keda h set ana liha el id

	}
	is_intialized=1;

#else
    panic("needs USE KHEAP");
#endif
}
int is_allocated(uint32 va) {
#if USE_KHEAP
    for(int i=0;i<MAX_USER_HEAP;i++){
        if(uheap[i].allocated==1){
            uint32 start = uheap[i].start;
            uint32 end = start + uheap[i].size;

            if(va >= start && va < end)
                return 1;
        }
    }
    return 0;

#else
    panic("needs USE KHEAP");
#endif
}

void add_allocated_user_va(uint32 user_va,uint32 user_allocated_size){
#if USE_KHEAP
	for(int i=0;i<MAX_USER_HEAP;i++){
		if(uheap[i].allocated==0){
			uheap[i].start=user_va;
			uheap[i].size=user_allocated_size;
			uheap[i].allocated=1;
			return;
		}

	}
	panic("UHEAP IS FULL");

#else
    panic("needs USE KHEAP");
#endif
}
uint32 remove_allocated_user_va(uint32 user_va){
#if USE_KHEAP
    for(int i=0;i<MAX_USER_HEAP;i++){
        if(uheap[i].allocated==1){

            if(user_va == uheap[i].start){
                uint32 user_size = uheap[i].size;
                uheap[i].allocated = 0;
                uheap[i].start = 0;
                uheap[i].size = 0;
                uheap[i].shared_id = -1;
                return user_size;
            }
        }
    }
    return 0;

#else
    panic("needs USE KHEAP");
#endif
}
//dih lel shared object 3ashan t preserve el id hhtago fi el sfree
void add_allocated_shared_va(uint32 shared_va,uint32 shared_allocated_size, int shared_id){
#if USE_KHEAP
	for(int i=0;i<MAX_USER_HEAP;i++){
		if(uheap[i].allocated==0){
			uheap[i].start=shared_va;
			uheap[i].size=shared_allocated_size;
			uheap[i].allocated=1;
			 uheap[i].shared_id = shared_id;
			return;
		}

	}
	panic("UHEAP IS FULL");

#else
    panic("needs USE KHEAP");
#endif
}

//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//

//==============================================
// [1] INITIALIZE USER HEAP:
//==============================================
int __firstTimeFlag = 1;
void uheap_init()
{
	if(__firstTimeFlag)
	{
		initialize_dynamic_allocator(USER_HEAP_START, USER_HEAP_START + DYN_ALLOC_MAX_SIZE);
		uheapPlaceStrategy = sys_get_uheap_strategy();
		uheapPageAllocStart = dynAllocEnd + PAGE_SIZE;
		uheapPageAllocBreak = uheapPageAllocStart;

		__firstTimeFlag = 0;
	}
}

//==============================================
// [2] GET A PAGE FROM THE KERNEL FOR DA:
//==============================================
int get_page(void* va)
{
	int ret = __sys_allocate_page(ROUNDDOWN(va, PAGE_SIZE), PERM_USER|PERM_WRITEABLE|PERM_UHPAGE);
	if (ret < 0)
		panic("get_page() in user: failed to allocate page from the kernel");
	return 0;
}

//==============================================
// [3] RETURN A PAGE FROM THE DA TO KERNEL:
//==============================================
void return_page(void* va)
{
	int ret = __sys_unmap_frame(ROUNDDOWN((uint32)va, PAGE_SIZE));
	if (ret < 0)
		panic("return_page() in user: failed to return a page to the kernel");
}

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

//=================================
// [1] ALLOCATE SPACE IN USER HEAP:
//=================================
void* malloc(uint32 size)
{
#if USE_KHEAP
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0) return NULL ;
	//==============================================================
	//TODO: [PROJECT'25.IM#2] USER HEAP - #1 malloc
	initialization_of_uheap();
	if(size<=DYN_ALLOC_MAX_BLOCK_SIZE){
			return alloc_block(size);
		}


  //rounding up le a2rab multiple of elpage size
	 uint32 num_of_pages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
	uint32 user_allocated_size=num_of_pages*PAGE_SIZE;
  //variables a check biha elfree pages
	uint32 max_user_free_pages_address = 0;
	int    max_user_free_pages_no  = 0;
	uint32 current_user_free_pages_address  = 0;
	int    current_user_free_pages_no   = 0;
   uint32 user_va = uheapPageAllocStart;

	while (user_va < uheapPageAllocBreak) {

	int reserved_page =is_allocated(user_va);
    //keda da free page w abd2 mn ando a count elfree pages ely ana mehtagaha
		 if (reserved_page==0) {
			if (current_user_free_pages_no == 0) current_user_free_pages_address = user_va;
			   current_user_free_pages_no++;
		}
		 else {
			//elpage dih allocated w abd2 baa ashouf el info ely maaia
			 if (current_user_free_pages_no == (int)num_of_pages) {
			   //lazem a store them 3ashan hhtaghom baad el loop 3ashan a allocate mn eladdress da
			    max_user_free_pages_address = current_user_free_pages_address;
			    max_user_free_pages_no   = current_user_free_pages_no;
			      break;//exact fit found khalas fa mesh mehtaga akamel
			   }
			            // fi max gdeed
			   if (current_user_free_pages_no > max_user_free_pages_no) {
			      max_user_free_pages_address = current_user_free_pages_address;
			      max_user_free_pages_no  = current_user_free_pages_no;
			    }
			     current_user_free_pages_no = 0;//hsfr tany el current w abd2 a count mn awel w gdeed
			    }

			  user_va += PAGE_SIZE;
	}
	//lw akher elheap kan fi free pages keda mt3mlhomsh count fa lazem a check w adkholhom fi elcount
	//mt3mlomsh count 3ashan ana lw fi akher elheap mesh hla2e page allocated fa omre ma hkhosh fi else
	//fa bel tale mesh h record el info ely maaia dih
	if (max_user_free_pages_no  != (int)num_of_pages) {//lw ana m3mltesh break w lafeet loop kamla fa ana keda mehtaga a3rf akher heta dih worst wla exact
	  if (current_user_free_pages_no == (int)num_of_pages) {
	     max_user_free_pages_address = current_user_free_pages_address;//la2eet elexact fit fi akher heta fi elheap
		 max_user_free_pages_no = current_user_free_pages_no;
		}
	  else if (current_user_free_pages_no > max_user_free_pages_no) {//la2eet elworst fit fi akher elheap
		    max_user_free_pages_address = current_user_free_pages_address;
		   max_user_free_pages_no = current_user_free_pages_no;
		}
	}
	uint32 alloc_user_start;
	if (max_user_free_pages_no >= (int)num_of_pages) {
		// use the located hole
		alloc_user_start = max_user_free_pages_address;
	 }
	 else {
		//le baad ma lafeet elheap kolo la2eet eno ana mehtaga mkan akbr mn elmax hata ely ande
		 //  fa lazem a extend el break
		uint32 allocated_user_after_break = user_allocated_size;
		if (USER_HEAP_MAX - uheapPageAllocBreak < allocated_user_after_break){

			return NULL; // mafesh makan kefaya
		}

		alloc_user_start = uheapPageAllocBreak;
		uheapPageAllocBreak += allocated_user_after_break;
	}
	sys_allocate_user_mem(alloc_user_start, user_allocated_size);


	add_allocated_user_va(alloc_user_start,user_allocated_size);

	return (void*)alloc_user_start;

	//panic("malloc() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}

//=================================
// [2] FREE SPACE FROM USER HEAP:
//=================================
void free(void* virtual_address)
{
#if USE_KHEAP
	initialization_of_uheap();
	//address null fa mesh mehtaga afree haga aslun
    if (virtual_address == NULL)
        return;

    //b type cast el pointer le 32 bit integer 3ashan a3rf at3amel maah
    uint32 user_va = (uint32)virtual_address;

    // lw kan small allocation(dynamic allocation)
    if (user_va < USER_HEAP_START) {
        free_block(virtual_address);
        return;
    }



    // a make sure eno within elrange 3ashan lw mesh keda h return
    if (user_va < uheapPageAllocStart || user_va >= uheapPageAllocBreak) {

        return;
    }
    uint32 user_va_size=remove_allocated_user_va(user_va);
    if (user_va_size == 0) {
    	// not allocated or double freed

    	return;
    }
    sys_free_user_mem(user_va, user_va_size);
    // hena ana msheet be aks ellogic an kfree hena abtadeet be en el elbreak ad elstart then bzwdo
    // le kol page allocated ala aks el kfree kont bbtde eno  equal elbreak w anzelo m3 kol page free
    uint32 new_user_break = uheapPageAllocStart;

    for(int i = 0; i < MAX_USER_HEAP; i++){
        if(uheap[i].allocated == 1){
            uint32 region_end = uheap[i].start + uheap[i].size;
            if(region_end > new_user_break){
                new_user_break = region_end;
            }
        }
    }

    uheapPageAllocBreak =new_user_break;



	//Comment the following line
	//panic("free() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}


//=================================
// [3] ALLOCATE SHARED VARIABLE:
//=================================
void* smalloc(char *sharedVarName, uint32 size, uint8 isWritable)
{
#if USE_KHEAP
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0) return NULL ;
	//==============================================================
	 initialization_of_uheap();
	 //rounding up le a2rab multiple of elpage size
	    uint32 num_of_pages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
        uint32 allocated_shared_va_size=num_of_pages*PAGE_SIZE;

	     //variables a check biha elfree pages
	    uint32 max_shared_free_pages_address = 0;
	    int max_shared_free_pages_no = 0;
	    uint32 current_shared_free_pages_address = 0;
	    int current_shared_free_pages_no = 0;
	    uint32 shared_va = uheapPageAllocStart;


	    while (shared_va < uheapPageAllocBreak) {
	    	int reserved_page = is_allocated(shared_va);

	    	if (reserved_page == 0) {
	    	    // free page {
	            if (current_shared_free_pages_no == 0)
	                current_shared_free_pages_address = shared_va;
	            current_shared_free_pages_no++;
	        } else {
	        	//elpage dih allocated w abd2 baa ashouf el info ely maaia
	            if (current_shared_free_pages_no == (int)num_of_pages) {
	            	//lazem a store them 3ashan hhtaghom baad el loop 3ashan a allocate mn eladdress da
	                max_shared_free_pages_address = current_shared_free_pages_address;
	                max_shared_free_pages_no = current_shared_free_pages_no;
	                break;//exact fit found khalas fa mesh mehtaga akamel
	            }
	            // fi max gdeed
	            if (current_shared_free_pages_no > max_shared_free_pages_no) {
	                max_shared_free_pages_address = current_shared_free_pages_address;
	                max_shared_free_pages_no = current_shared_free_pages_no;
	            }
	            //hsfr tany el current w abd2 a count mn awel w gdeed
	            current_shared_free_pages_no = 0;
	        }//go to the next page
	        shared_va += PAGE_SIZE;
	    }
	    //lw akher elheap kan fi free pages keda mt3mlhomsh count fa lazem a check w adkholhom fi elcount
	        //mt3mlomsh count 3ashan ana lw fi akher elheap mesh hla2e page allocated fa omre ma hkhosh fi else
	        //fa bel tale mesh h record el info ely maaia dih
	    if (max_shared_free_pages_no != (int)num_of_pages) {
	    	//lw ana m3mltesh break w lafeet loop kamla fa ana keda mehtaga a3rf akher heta dih worst wla exact
	        if (current_shared_free_pages_no == (int)num_of_pages) {
	        	//la2eet elexact fit fi akher heta fi elheap
	            max_shared_free_pages_address = current_shared_free_pages_address;
	            max_shared_free_pages_no = current_shared_free_pages_no;
	        }
	        else if (current_shared_free_pages_no > max_shared_free_pages_no) {
	        	//la2eet elworst fit fi akher elheap
	        	max_shared_free_pages_address = current_shared_free_pages_address;
	            max_shared_free_pages_no = current_shared_free_pages_no;
	        }
	    }

	    uint32 alloc_shared_start;
	    if (max_shared_free_pages_no >= (int)num_of_pages) {
	    	// use the located hole
	        alloc_shared_start = max_shared_free_pages_address;
	    } else {
	    	//le baad ma lafeet elheap kolo la2eet eno ana mehtaga mkan akbr mn elmax hata ely ande
	       //  fa lazem a extend el break

	        if (USER_HEAP_MAX - uheapPageAllocBreak < allocated_shared_va_size) {

	            return NULL;//mafesh makan kefaya
	        }
	        alloc_shared_start = uheapPageAllocBreak;
	        uheapPageAllocBreak += allocated_shared_va_size;
	    }


	    int shared_result = sys_create_shared_object(sharedVarName, size, isWritable, (void*)alloc_shared_start);
	    if (shared_result < 0) {
	    	uheapPageAllocBreak -= allocated_shared_va_size;
	        return NULL;
	    }

	    add_allocated_shared_va(alloc_shared_start, allocated_shared_va_size, shared_result);


	    return (void*)alloc_shared_start;

	//TODO: [PROJECT'25.IM#3] SHARED MEMORY - #2 smalloc
	//Your code is here
	//Comment the following line
	//panic("smalloc() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}
//========================================
// [4] SHARE ON ALLOCATED SHARED VARIABLE:
//========================================
void* sget(int32 ownerEnvID, char *sharedVarName)
{
#if USE_KHEAP
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	//==============================================================
	 initialization_of_uheap();
	uint32 size=sys_size_of_shared_object( ownerEnvID, sharedVarName);
	//lw elshared object mesh mawgoda
	if(size<0)
		return NULL;

	//bageeb elnum of pages abd2 el custom fit
	uint32 num_of_pages=ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
	uint32 allocated_shared_get_va_size=num_of_pages*PAGE_SIZE;



	  //variables a check biha elfree pages
	uint32 max_shared_get_free_pages_address = 0;
	int max_shared_get_free_pages_no = 0;
	uint32 current_shared_get_free_pages_address = 0;
	int current_shared_get_free_pages_no = 0;
	uint32 shared_get_va = uheapPageAllocStart;


	while (shared_get_va < uheapPageAllocBreak) {
		int reserved_page = is_allocated(shared_get_va);

	  if (reserved_page == 0) {
		// free page {
		if (current_shared_get_free_pages_no == 0)
		      current_shared_get_free_pages_address = shared_get_va;
		      current_shared_get_free_pages_no++;
		} else {
		   //elpage dih allocated w abd2 baa ashouf el info ely maaia
		    if (current_shared_get_free_pages_no == (int)num_of_pages) {
		       //lazem a store them 3ashan hhtaghom baad el loop 3ashan a allocate mn eladdress da
		      max_shared_get_free_pages_address = current_shared_get_free_pages_address;
		      max_shared_get_free_pages_no = current_shared_get_free_pages_no;
		      break;//exact fit found khalas fa mesh mehtaga akamel
		     }
		    // fi max gdeed
		    if (current_shared_get_free_pages_no > max_shared_get_free_pages_no) {
		     max_shared_get_free_pages_address = current_shared_get_free_pages_address;
		     max_shared_get_free_pages_no = current_shared_get_free_pages_no;
		    }
		            //hsfr tany el current w abd2 a count mn awel w gdeed
		            current_shared_get_free_pages_no = 0;
		}//go to the next page
		  shared_get_va += PAGE_SIZE;
	}
	//lw akher elheap kan fi free pages keda mt3mlhomsh count fa lazem a check w adkholhom fi elcount
	//mt3mlomsh count 3ashan ana lw fi akher elheap mesh hla2e page allocated fa omre ma hkhosh fi else
	//fa bel tale mesh h record el info ely maaia dih
	if (max_shared_get_free_pages_no != (int)num_of_pages) {
		//lw ana m3mltesh break w lafeet loop kamla fa ana keda mehtaga a3rf akher heta dih worst wla exact
		if (current_shared_get_free_pages_no == (int)num_of_pages) {
		   //la2eet elexact fit fi akher heta fi elheap
		   max_shared_get_free_pages_address = current_shared_get_free_pages_address;
		   max_shared_get_free_pages_no = current_shared_get_free_pages_no;
		 }
		 else if (current_shared_get_free_pages_no > max_shared_get_free_pages_no) {
		      //la2eet elworst fit fi akher elheap
		     max_shared_get_free_pages_address = current_shared_get_free_pages_address;
		     max_shared_get_free_pages_no = current_shared_get_free_pages_no;
		   }
	 }

	 uint32 alloc_shared_get_start;
	 if (max_shared_get_free_pages_no >= (int)num_of_pages) {
		// use the located hole
		  alloc_shared_get_start = max_shared_get_free_pages_address;
	 }
	 else {
		 //le baad ma lafeet elheap kolo la2eet eno ana mehtaga mkan akbr mn elmax hata ely ande
		 //  fa lazem a extend el break

		 if (USER_HEAP_MAX - uheapPageAllocBreak < allocated_shared_get_va_size) {

		       return NULL;//mafesh makan kefaya
		   }
		 alloc_shared_get_start = uheapPageAllocBreak;
		  uheapPageAllocBreak += allocated_shared_get_va_size;
	 }




	 int shareID = sys_get_shared_object(ownerEnvID, sharedVarName, (void*)alloc_shared_get_start);
	 if (shareID < 0){
		 uheapPageAllocBreak -= allocated_shared_get_va_size;

		return NULL;
	 }

	 add_allocated_shared_va(alloc_shared_get_start, allocated_shared_get_va_size, shareID);

	 //return el va on success
	 return (void*)alloc_shared_get_start;


	//TODO: [PROJECT'25.IM#3] SHARED MEMORY - #4 sget
	//Your code is here
	//Comment the following line
	//panic("sget() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}


//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//


//=================================
// REALLOC USER SPACE:
//=================================
//	Attempts to resize the allocated space at "virtual_address" to "new_size" bytes,
//	possibly moving it in the heap.
//	If successful, returns the new virtual_address, in which case the old virtual_address must no longer be accessed.
//	On failure, returns a null pointer, and the old virtual_address remains valid.

//	A call with virtual_address = null is equivalent to malloc().
//	A call with new_size = zero is equivalent to free().

//  Hint: you may need to use the sys_move_user_mem(...)
//		which switches to the kernel mode, calls move_user_mem(...)
//		in "kern/mem/chunk_operations.c", then switch back to the user mode here
//	the move_user_mem() function is empty, make sure to implement it.
void *realloc(void *virtual_address, uint32 new_size)
{
#if USE_KHEAP
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	//==============================================================
	//el va da be null fa da any akne ba allocate mn awel w gdeed
		if (virtual_address == NULL)
			 return malloc(new_size);
		//le elsize be zero fa da maanaha ene b free it
		if (new_size == 0)
		{
		  free(virtual_address);
		  return NULL;
		}
		uint32 va =(uint32) virtual_address;
		if (va < USER_HEAP_START) {
			//dynamic reallocation
		  return realloc_block(virtual_address, new_size);
		}

		//mehtaga a3rf el allocation size eladeema bta3t el va da 3ashan ala asaso ashouf ana h expand wla a shrink
		uint32 old_user_size = 0;
		int found_in_uheap=-1;
		for (int i = 0; i < MAX_USER_HEAP; i++) {
			if (uheap[i].allocated == 1 && uheap[i].start == va) {
					old_user_size = uheap[i].size;
					found_in_uheap=i;
					break;
			}
		}
		// Not found or aw mesh valid
		if (found_in_uheap==-1 || old_user_size == 0) {

				return NULL;
		}
		uint32 old_user_num_of_pages = old_user_size / PAGE_SIZE;
		uint32 new_user_num_of_pages = ROUNDUP(new_size, PAGE_SIZE) / PAGE_SIZE;
		uint32 new_user_allocated_size = new_user_num_of_pages * PAGE_SIZE;

		//lw el two sizes equal
		if(new_user_num_of_pages==old_user_num_of_pages){

			return virtual_address;
		}

		//lw el new size smaller than el old size fa keda hshrink w afree elextra unneeded size
		if(new_user_num_of_pages<old_user_num_of_pages){
			uint32 pages_to_free=old_user_num_of_pages-new_user_num_of_pages;
			uint32 address_to_free_from=va+new_user_num_of_pages*PAGE_SIZE;
			uint32 size_of_freeing=pages_to_free*PAGE_SIZE;
			//calling el function dih 3ashan hia el b tfree
			sys_free_user_mem(address_to_free_from, size_of_freeing);

			//h update eluheap functions
			uheap[found_in_uheap].size=new_user_allocated_size;
			//lw tl3t b unmap pages fi elakher fa alzem keda anzel elbreak
			if (va+ old_user_size== uheapPageAllocBreak) {
				uheapPageAllocBreak=va+new_user_allocated_size;
			}

			return virtual_address;

		}

		//lw elsize elgdeed akbr mn el old size
		//mehtaga a3rf mehtaga kam page zeiada
		 uint32 extra_pages_for_allocation=new_user_num_of_pages-old_user_num_of_pages;
		 uint32 address_to_add_to=va+old_user_size;
		 int expand=1;//flag y2ole mmkn a expand wla la
		 for(uint32 i=0;i<extra_pages_for_allocation;i++){
		 	  //mehtaga a check elpages ely wraha ashofha fadia wla laa
		 	 uint32 checked_user_va=address_to_add_to+i*PAGE_SIZE;
		 	if (is_allocated(checked_user_va)) {
		 		expand = 0;
		 		break;
		 	}
		 }
		//case1) mmkn a expand in place
		 if(expand==1){
			 //lw mafesh enough space fi eluheap
			if (address_to_add_to + extra_pages_for_allocation*PAGE_SIZE > USER_HEAP_MAX) {
			 	return NULL;
			}
		   sys_allocate_user_mem(address_to_add_to,extra_pages_for_allocation*PAGE_SIZE);

		 	//h update el uheap function
		     uheap[found_in_uheap].size=new_user_allocated_size;

		     if (va+old_user_size == uheapPageAllocBreak) {
		    		uheapPageAllocBreak = va+new_user_allocated_size;
		    	}

				return virtual_address;

		 }


		//case2)mafesh enough space for expansion fa h allocate mn awel w gded fa mkan tany

		 void* reallocated_user_ptr=malloc( new_size);
		 //lw el malloc failed(mafesh mkan kefaia msln y allocaed kol elpages dih wara baadha)
		 if (reallocated_user_ptr == NULL)
		 		return NULL;
          sys_move_user_mem(va,(uint32)reallocated_user_ptr,old_user_size);
		 //hashel baa elold data w afree mkanha mn elmemory 3asahan ybaa mkan fady a2dr aallocate fih baad keda
		 	free(virtual_address);
		 	return reallocated_user_ptr;


	//panic("realloc() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}


//=================================
// FREE SHARED VARIABLE:
//=================================
//	This function frees the shared variable at the given virtual_address
//	To do this, we need to switch to the kernel, free the pages AND "EMPTY" PAGE TABLES
//	from main memory then switch back to the user again.
//
//	use sys_delete_shared_object(...); which switches to the kernel mode,
//	calls delete_shared_object(...) in "shared_memory_manager.c", then switch back to the user mode here
//	the delete_shared_object() function is empty, make sure to implement it.
void sfree(void* virtual_address)
{
#if USE_KHEAP
	initialization_of_uheap();
	if (virtual_address == NULL)
	        return;
	//b type cast el pointer le 32 bit integer 3ashan a3rf at3amel maah
	  uint32 shared_free_va = (uint32)virtual_address;
	 if (shared_free_va < uheapPageAllocStart || shared_free_va >= USER_HEAP_MAX)
	       return;


	//mehtaga ageeb elid bta3 shared obj and el va da
    int shared_id_result=-1;

	 for(int i = 0; i < MAX_USER_HEAP; i++){
	        if(uheap[i].allocated == 1){
	        	if(shared_free_va==uheap[i].start){
	        		shared_id_result=uheap[i].shared_id;
	        	     break;
	        	 }
	        }
	  }

	 if(shared_id_result==-1){

		 return;
	 }
	//h call elfunction dih 3ashan t free mn steps eldoctor
	 sys_delete_shared_object(shared_id_result, (void*)shared_free_va);
      //hena h shelo mn el uheap data structure bta3te
	  remove_allocated_user_va(shared_free_va);
	  //h update elbreak tany
	  uint32 new_shared_break = uheapPageAllocStart;
	  for(int i = 0; i < MAX_USER_HEAP; i++){
	         if(uheap[i].allocated == 1){
	             uint32 region_end = uheap[i].start + uheap[i].size;
	             if(region_end > new_shared_break){
	                 new_shared_break = region_end;
	             }
	         }
	     }

	   uheapPageAllocBreak =new_shared_break;


	//Comment the following line
	//panic("sfree() is not implemented yet...!!");

	//	1) you should find the ID of the shared variable at the given address
	//	2) you need to call sys_freeSharedObject()

#else
    panic("needs USE KHEAP");
#endif
}


//==================================================================================//
//========================== MODIFICATION FUNCTIONS ================================//
//==================================================================================//
