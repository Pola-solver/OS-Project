#include "kheap.h"
#include <inc/memlayout.h>
#include <inc/dynamic_allocator.h>
#include <kern/conc/sleeplock.h>
#include <kern/proc/user_environment.h>
#include <kern/mem/memory_manager.h>
#include "../conc/kspinlock.h"

struct kspinlock kmalock;


//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
void kheap_init()
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		initialize_dynamic_allocator(KERNEL_HEAP_START, KERNEL_HEAP_START + DYN_ALLOC_MAX_SIZE);
		set_kheap_strategy(KHP_PLACE_CUSTOMFIT);
		kheapPageAllocStart = dynAllocEnd + PAGE_SIZE;
		kheapPageAllocBreak = kheapPageAllocStart;
	}
	//==================================================================================
	//==================================================================================
}

//==============================================
// [2] GET A PAGE FROM THE KERNEL FOR DA:
//==============================================

int get_page(void* va)
{
    int ret = alloc_page(ptr_page_directory, ROUNDDOWN((uint32)va, PAGE_SIZE), PERM_WRITEABLE, 1);
    if (ret < 0)
        panic("get_page() in kern: failed to allocate page from the kernel");
    return 0;
}
//==============================================
// [3] RETURN A PAGE FROM THE DA TO KERNEL:
//==============================================

void return_page(void* va)
{
    unmap_frame(ptr_page_directory, ROUNDDOWN((uint32)va, PAGE_SIZE));
}

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
//===================================
// [1] ALLOCATE SPACE IN KERNEL HEAP:
//===================================

#define PERM_ALLOC_END 0x200

void* kmalloc(unsigned int size)
{
#if USE_KHEAP
    if (size <= DYN_ALLOC_MAX_BLOCK_SIZE)
        return alloc_block(size);


    acquire_kspinlock(&kmalock);

    if (kheapPageAllocStart == 0) kheapPageAllocStart = KERNEL_HEAP_START;
    if (kheapPageAllocBreak == 0) kheapPageAllocBreak = KERNEL_HEAP_START;
    //rounding up le a2rab multiple of elpage size
    uint32 num_pages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;

    //variables a check biha elfree pages
    uint32 max_free_pages_address = 0;
    int max_free_pages_no = 0;
    uint32 current_free_pages_address = 0;
    int current_free_pages_no = 0;
    uint32 va = kheapPageAllocStart;

    while (va < kheapPageAllocBreak) {
        uint32* ptr = NULL;
        //3ashan ashouf elpage free wla laa
        get_page_table(ptr_page_directory, va, &ptr);

        //keda da free page w abd2 mn ando a count elfree pages ely ana mehtagaha
        if (ptr == NULL || ptr[PTX(va)] == 0) {
            if (current_free_pages_no == 0)
                current_free_pages_address = va;
            current_free_pages_no++;
        } else {
        	//elpage dih allocated w abd2 baa ashouf el info ely maaia
            if (current_free_pages_no == (int)num_pages) {
            	//lazem a store them 3ashan hhtaghom baad el loop 3ashan a allocate mn eladdress da
                max_free_pages_address = current_free_pages_address;
                max_free_pages_no = current_free_pages_no;
                break;//exact fit found khalas fa mesh mehtaga akamel
            }
            // fi max gdeed
            if (current_free_pages_no > max_free_pages_no) {
                max_free_pages_address = current_free_pages_address;
                max_free_pages_no = current_free_pages_no;
            }
            //hsfr tany el current w abd2 a count mn awel w gdeed
            current_free_pages_no = 0;
        }
        va += PAGE_SIZE;
    }
    //lw akher elheap kan fi free pages keda mt3mlhomsh count fa lazem a check w adkholhom fi elcount
        //mt3mlomsh count 3ashan ana lw fi akher elheap mesh hla2e page allocated fa omre ma hkhosh fi else
        //fa bel tale mesh h record el info ely maaia dih
    if (max_free_pages_no != (int)num_pages) {
    	//lw ana m3mltesh break w lafeet loop kamla fa ana keda mehtaga a3rf akher heta dih worst wla exact
        if (current_free_pages_no == (int)num_pages) {
        	//la2eet elexact fit fi akher heta fi elheap
            max_free_pages_address = current_free_pages_address;
            max_free_pages_no = current_free_pages_no;
        }
        else if (current_free_pages_no > max_free_pages_no) {
        	//la2eet elworst fit fi akher elheap
        	max_free_pages_address = current_free_pages_address;
            max_free_pages_no = current_free_pages_no;
        }
    }

    uint32 alloc_start;
    if (max_free_pages_no >= (int)num_pages) {
    	// use the located hole
        alloc_start = max_free_pages_address;
    } else {
    	//le baad ma lafeet elheap kolo la2eet eno ana mehtaga mkan akbr mn elmax hata ely ande
    	  //  fa lazem a extend el break
        uint32 allocated_after_break = num_pages * PAGE_SIZE;
        if (KERNEL_HEAP_MAX - kheapPageAllocBreak < allocated_after_break) {
            release_kspinlock(&kmalock);
            return NULL;//mafesh makan kefaya
        }
        alloc_start = kheapPageAllocBreak;
        kheapPageAllocBreak += allocated_after_break;
    }

    // Allocate and map frames
    for (uint32 i = 0; i < num_pages; i++) {
        struct FrameInfo* frame = NULL;
        if (allocate_frame(&frame) != 0 || frame == NULL) {
        	 //lw elallocation failed y return null(mafesh free frames tanya fi elsystem msln)
        	 //fa msln lw ana 3aiza a map 3 pages fa la2eet 2 frames fadieen w amlt mapping tmam geet and talet page
        	 //w ml2tsh frame fady fa keda ana lazem a unmap elframes ely fatet (1&2) 3ashan lazem ya ema a map
        	 //el va bel num of pages ely howa ,ehtagha kolha ya ema laa minf3sh akho part w aseeb part
            for (uint32 j = 0; j < i; j++) {
                uint32* ptr_page_table = NULL;
                struct FrameInfo* frame = get_frame_info(ptr_page_directory, alloc_start + j * PAGE_SIZE, &ptr_page_table);
                if (frame != NULL && ptr_page_table != NULL) {
                	//set elentry bta3tha be zero
                    ptr_page_table[PTX(alloc_start + j * PAGE_SIZE)] = 0;
                    //awel hga h derement elcount 3ashan lw hia fi ay shared processes
                    if (frame->references > 0)
                    	frame->references--;
                    //then lma twsl zero maana keda enha not used any more fa a free it
                    if (frame->references == 0)
                    	free_frame(frame);
                }
            }
            release_kspinlock(&kmalock);
            return NULL;
        }

        uint32 page_va = alloc_start + i * PAGE_SIZE;
        uint32 perms = PERM_WRITEABLE | PERM_PRESENT;

        // b mark the last page with PERM_ALLOC_END(3ashan el kfree)
        if (i == num_pages - 1) {
            perms |= PERM_ALLOC_END;
        }

        int mapping = map_frame(ptr_page_directory, frame, page_va, perms);
        //!=0 3ashan el mapping btreturn 0 on success fa ana ba2oul lw failed
        if (mapping != 0) {
            // bardo lw elmapping failed fi wahda lazem
        	//a unmap kolo kman
            free_frame(frame);
            for (uint32 j = 0; j < i; j++) {
                uint32* ptr_page_table = NULL;
                struct FrameInfo* frame = get_frame_info(ptr_page_directory, alloc_start + j * PAGE_SIZE, &ptr_page_table);
                if (frame != NULL && ptr_page_table != NULL) {
                    ptr_page_table[PTX(alloc_start + j * PAGE_SIZE)] = 0;
                    if (frame->references > 0) frame->references--;
                    if (frame->references == 0) free_frame(frame);
                }
            }
            release_kspinlock(&kmalock);
            return NULL;
        }
    }

    release_kspinlock(&kmalock);
    return (void*)alloc_start;
#else
    panic("needs USES_KHEAP");
#endif
}

void kfree(void* virtual_address)
{
#if USE_KHEAP
	//address null fa mesh mehtaga afree haga aslun
    if (virtual_address == NULL)
        return;

    //b type cast el pointer le 32 bit integer 3ashan a3rf at3amel maah
    uint32 va = (uint32)virtual_address;

    // lw kan small allocation(dynamic allocation)
    if (va < KERNEL_HEAP_START) {
        free_block(virtual_address);
        return;
    }


    acquire_kspinlock(&kmalock);

    // a make sure eno within elrange 3ashan lw mesh keda h return
    if (va < kheapPageAllocStart || va >= kheapPageAllocBreak) {
        release_kspinlock(&kmalock);
        return;
    }
    //counting number of pages ely el va bi allocate it
    uint32 num_of_pages = 0;
    uint32 current_va = va;//bbd2 mn elva ely howa edhone 3ashan a3rf how b allocate lehad feen w free kolohom


    while (current_va < kheapPageAllocBreak) {
        uint32 *ptr = NULL;
        //bageeb el page table lel va da
        get_page_table(ptr_page_directory, current_va, &ptr);

        //lw mafesh page table mawgooda lel address m3na keda enha never allocated(never mapped aslun)fa hbreak
        if (ptr == NULL)
            break;
       //bageeb elentry bta3tha
        uint32 pte = ptr[PTX(current_va)];

        //hbreak 3ashan keda ana wslt le el end of allocated region amtn ely baadiha hikoun kolo free
        //(preserves old "free-blocked guard pages" behavior).
        if (pte == 0 && current_va != va)
            break;


        num_of_pages++;

        //Check if this is the last page of the allocation bta3 el va ely ana 3aizah fa keda hkoun khlst
        //el allocated region bta3 elva daa fa hbreak
        if (pte & PERM_ALLOC_END) {
            break;
        }
        //otherwise yrouh lelpage ely baadiha w ybd2 y check tany and so on
        current_va += PAGE_SIZE;
    }

    //lw baad ma khlst w ml2tesh wala page at least mehtaga en ana a free it
    if (num_of_pages == 0) {
        release_kspinlock(&kmalock);
        return;
    }

    // Free all frames and unmap pages
    for (uint32 i = 0; i < num_of_pages; ++i) {
        uint32 page_va = va + i * PAGE_SIZE;

        // Get frame mapped to this virtual address before unmapping 3ashan a3rf a free it
        uint32 *ptr_page_table = NULL;
        struct FrameInfo *frame = get_frame_info(ptr_page_directory, page_va, &ptr_page_table);

        if (ptr_page_table != NULL) {

           //set el bits kolha be zero w keda unmapped khalas
            ptr_page_table[PTX(page_va)] = 0;

            //lw kan elframe da used fi ay shared process fa decrement its count bs
            if (frame != NULL) {
                if (frame->references > 0) {
                    frame->references--;
                }
                // lw kan khalas elrefernce be zero ybaa da mesh used fi ay process anymore
                //fa hrg3o le free frames
                if (frame->references == 0) {
                    free_frame(frame);
                }
            }


        } else {
            //dih hetet elguard eno lw ana elpresent bit 0 aw missing fa bskip elpage
        	//w mesh bfree it lakn lw 3mlt return hibaa ghalat fi el later on freeing pages
        }
    }

    //baad ma i freed elpages 3aiza anzel elbreak baa(lw ana kont bfree mn akher elheap)
    uint32 new_break = kheapPageAllocBreak;

    while (new_break > kheapPageAllocStart) {
    	//3aiza kol mara anzel elbreak page kman w ashouf rlpage dih fadia wla laa
    	//fa hkhle variable check_va da equal elbreak - page size kol mara
        uint32 check_va = new_break - PAGE_SIZE;
        uint32 *ptr = NULL;
        get_page_table(ptr_page_directory, check_va, &ptr);

        // Check if page is free
        //  elpage htkoun free lw mafesh page tabla lel va da aw mawgod bs elentry be zero
        // Do NOT consider it free if PTE exists but PRESENT==0 (guard page).
        if (ptr == NULL || ptr[PTX(check_va)] == 0) {
                    new_break = check_va;
            } else {
            	//ybaa elpage dih allocated w sa3etha mesh hahrak elbreak tany
                break;
            }

    }
    //fi elakher hakhle elkheapbreak bel break elgdeed bta3e
    kheapPageAllocBreak = new_break;

    release_kspinlock(&kmalock);
#else
    panic("needs USE KHEAP");
#endif
}

//=================================
// [3] FIND VA OF GIVEN PA:
//=================================

unsigned int kheap_virtual_address(unsigned int physical_address)
{
#if USE_KHEAP
    uint32 pa_page = ROUNDDOWN(physical_address, PAGE_SIZE);
    struct FrameInfo* frame = to_frame_info(pa_page);

    if (frame == NULL || frame->va == 0 ||
        frame->va < KERNEL_HEAP_START || frame->va >= KERNEL_HEAP_MAX)
        return 0;

    uint32 offset = physical_address & (PAGE_SIZE - 1);
    return frame->va + offset;

#else
    panic("needs USE KHEAP");
#endif
}
//=================================
// [4] FIND PA OF GIVEN VA:
//=================================

unsigned int kheap_physical_address(unsigned int virtual_address)
{
#if USE_KHEAP
    uint32* ptr_page_table = NULL;
    get_page_table(ptr_page_directory, virtual_address, &ptr_page_table);

    if (ptr_page_table == NULL)
        return 0;

    uint32 pte = ptr_page_table[PTX(virtual_address)];

    if ((pte & PERM_PRESENT) == 0)
        return 0;

    uint32 physical_add = (pte & 0xFFFFF000) | (virtual_address & 0x00000FFF);
    return physical_add;

#else
    panic("needs USE KHEAP");
#endif
}
//=================================================================================//
//============================== BONUS FUNCTION ===================================//
//=================================================================================//
// krealloc():

//	Attempts to resize the allocated space at "virtual_address" to "new_size" bytes,
//	possibly moving it in the heap.
//	If successful, returns the new virtual_address, in which case the old virtual_address must no longer be accessed.
//	On failure, returns a null pointer, and the old virtual_address remains valid.

//	A call with virtual_address = null is equivalent to kmalloc().
//	A call with new_size = zero is equivalent to kfree().

extern __inline__ uint32 get_block_size(void *va);

void *krealloc(void *virtual_address, uint32 new_size)
{
#if USE_KHEAP
	//el va da be null fa da any akne ba allocate mn awel w gdeed
	if (virtual_address == NULL)
		 return kmalloc(new_size);
	//le elsize be zero fa da maanaha ene b free it
	if (new_size == 0)
	{
	  kfree(virtual_address);
	  return NULL;
	}
	uint32 va =(uint32) virtual_address;
	//reallocating small blocks
	if (va < KERNEL_HEAP_START) {
	//h call el realloc block fi el dynamic allocation
	  return realloc_block(virtual_address, new_size);
	}
	acquire_kspinlock(&kmalock);
	//mehtaga a3rf el allocation size eladeema bta3t el va da 3ashan ala asaso ashouf ana h expand wla a shrink
	//ha keda lazem ageeb el num of pages el adeema
	uint32 old_num_of_pages=0;
	uint32 current_va=va;
	while(current_va<kheapPageAllocBreak) {
		uint32 *ptr=NULL;
		get_page_table(ptr_page_directory,current_va,&ptr);
	   if(ptr==NULL)
			break;

	  uint32 pte = ptr[PTX(current_va)];//bageeb elentry of the page
	  if ((pte & PERM_PRESENT) == 0) {
	     // Skip unmapped pages (guard pages)
	       current_va += PAGE_SIZE;
	       continue;
	  }
	  old_num_of_pages++;

	  if (pte & PERM_ALLOC_END) //keda wslt le akher page allocated bel va da fa hbreak khalas
		   break;

	  current_va+=PAGE_SIZE;//go to the next page and check
	}
	uint32 old_va_allocated_size=old_num_of_pages*PAGE_SIZE;

	//h round up elsize el gdeed 3ashan ashouf hikhaod kam page
	 uint32 new_num_of_pages = ROUNDUP(new_size, PAGE_SIZE) / PAGE_SIZE;
	 if(new_num_of_pages<old_num_of_pages){
		 //h minus elnum of pages 3ashan a3rf ana mehtaga afree kam page
		uint32 pages_to_be_freed = old_num_of_pages-new_num_of_pages;
		//eladdress ely hbd2 mn ando a unmap elextra pages
		uint32 start_freeing_from_va=va+new_num_of_pages*PAGE_SIZE;
		 for(uint32 i=0;i<pages_to_be_freed;i++){
			 //kol mara ha unmap page
			 uint32 unneeded_va=start_freeing_from_va+i*PAGE_SIZE;
			 unmap_frame(ptr_page_directory ,unneeded_va);
		 }
		 //baadiha mehtaga aghair el PERM_ALLOC_END le akher page fi el size elgdeed baa
		 uint32 new_last_page_va = va + (new_num_of_pages - 1) * PAGE_SIZE;//-1 3ashan ana zero index
		 uint32* ptr_page_table = NULL;
		  get_page_table(ptr_page_directory, new_last_page_va, &ptr_page_table);
		if (ptr_page_table != NULL) {

		   //h set liha el alloc end fi el entry bta3tha 3ashan a3rf en dih akher page alloacted(lw geet a free tany msln)
			ptr_page_table[PTX(new_last_page_va)] |= PERM_ALLOC_END;

		 }
		  //lw tl3t b unmap pages fi elakher fa alzem keda anzel elbreak
		  if (va+ old_va_allocated_size== kheapPageAllocBreak) {
		     kheapPageAllocBreak=va+new_num_of_pages*PAGE_SIZE;
		  }

	 release_kspinlock(&kmalock);
	return virtual_address;

	}
	 //lw elsize eladeem equal elsize elgdeed fa mesh hghiar haga
	if(new_num_of_pages==old_num_of_pages){
		 release_kspinlock(&kmalock);
		 return virtual_address;
	 }

  //lw elsize elgdeed akbr mn el old size
  //mehtaga a3rf mehtaga kam page zeiada

	 uint32 extra_pages_to_be_allocated=new_num_of_pages-old_num_of_pages;
	 //el address ely hbd2 a add mn ando w ashouf fi mkan wla laa
	 uint32 start_adding_from_va=va+old_va_allocated_size;
	 int expand=1;//flag y2ole mmkn a expand wla la
     //awel haga mehtaga ashouf elspace ely wraha w upon it hmshe ala any case
	 for(uint32 i=0;i<extra_pages_to_be_allocated;i++){
	  //mehtaga a check elpages ely wraha ashofha fadia wla laa
	   uint32 checked_va=start_adding_from_va+i*PAGE_SIZE;
	   uint32* ptr_va=NULL;
	   get_page_table(ptr_page_directory, checked_va, &ptr_va);
	   if (ptr_va != NULL) {
		uint32 page_pte=ptr_va[PTX(checked_va)];
		//keda elpage ely wraha allocated fa mesh hinf3 a expand it fi mkanha
		if(page_pte & PERM_PRESENT){
			expand=0;
			break;
		  }
	   }
	  }

	 //case1)lw kan fih wraha mkan fady fa a2dar allocate it w a expand it n place
	if(expand==1){
	  for(uint32 i=0;i<extra_pages_to_be_allocated;i++){
		uint32 needed_va=start_adding_from_va+i*PAGE_SIZE;
		struct FrameInfo* frame = NULL;
		//lw mapping failed fi page mnhom fa lazem y unmap elba2e kman(roll back)
		 //mafesh frames fadia tany msln aw keda
		if (allocate_frame(&frame) != 0 || frame == NULL) {
		  for (uint32 j = 0; j < i; j++) {
			 unmap_frame(ptr_page_directory, start_adding_from_va+ j * PAGE_SIZE);
		   }
		  release_kspinlock(&kmalock);
		  return NULL;
		}
		//gher keda y map kol elextra address ely ana mehtagah
		map_frame(ptr_page_directory, frame, needed_va, PERM_WRITEABLE | PERM_PRESENT);
			 }
		//baadiha mehtaga aghair el PERM_ALLOC_END le akher page fi el size elgdeed baa
		//bs hena mokhtlfa fe eny lazem ashel mn old_last_page el el alloc end w a set it lel old_new _page
		uint32 new_last_page_va = va + (new_num_of_pages - 1) * PAGE_SIZE;
		uint32 old_last_page_va = va + (old_num_of_pages - 1) * PAGE_SIZE;
		 //clearing alloc end from the old_last_page_entry
		 uint32* ptr1_page_table = NULL;
		  get_page_table(ptr_page_directory, old_last_page_va, &ptr1_page_table);
		 if (ptr1_page_table != NULL) {
		   uint32 pte1=ptr1_page_table[PTX(old_last_page_va)];
		     pte1 &= ~PERM_ALLOC_END;
		    ptr1_page_table[PTX(old_last_page_va)] = pte1;
		 }
		//setting alloc end in new_last_page entry
		 uint32* ptr2_page_table = NULL;
		 get_page_table(ptr_page_directory, new_last_page_va, &ptr2_page_table);
		if (ptr2_page_table != NULL) {
			 uint32 pte2=ptr2_page_table[PTX(new_last_page_va)];
			 pte2 |= PERM_ALLOC_END;
			 ptr2_page_table[PTX(new_last_page_va)] = pte2;
		}
		uint32 new_end = va + new_num_of_pages * PAGE_SIZE;
		if (va+old_va_allocated_size == kheapPageAllocBreak) {
				  kheapPageAllocBreak = new_end;
				}
		 release_kspinlock(&kmalock);
		 return virtual_address; //hibaa howa howa bs eno et3amlo expansion fi mkano
	 }


	//case2)mafesh mkan wraha fa hakhod elpage size kolha w allocate it fi mkan tany
	//bs lazem sa3etha a copy el old data then a free elmkan eladeem(expand=0)

	//akne be allocate el size elgdeed bel kmalloc aade
	release_kspinlock(&kmalock);
	void* reallocated_ptr=kmalloc( new_size);
	//lw el kmalloc failed(mafesh mkan kefaia msln y allocaed kol elpages dih wara baadha)
	if (reallocated_ptr == NULL)
		return NULL;
	//copying old data into the new one
	memcpy(reallocated_ptr,virtual_address, old_va_allocated_size);
	//hashel baa elold data w afree mkanha mn elmemory 3asahan ybaa mkan fady a2dr aallocate fih baad keda
	kfree(virtual_address);
	return reallocated_ptr;


	//Comment the following line
	//panic("krealloc() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}
