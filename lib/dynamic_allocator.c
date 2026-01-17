/*
 * dynamic_allocator.c
 *
 *  Created on: Sep 21, 2023
 *      Author: HP
 */
#include <inc/assert.h>
#include <inc/string.h>
#include "../inc/dynamic_allocator.h"

#ifdef FOS_KERNEL
#include <kern/conc/ksemaphore.h>
#endif
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//==================================
//==================================
// [1] GET PAGE VA:
//==================================
__inline__ uint32 to_page_va(struct PageInfoElement *ptrPageInfo)
{
	if (ptrPageInfo < &pageBlockInfoArr[0] || ptrPageInfo >= &pageBlockInfoArr[DYN_ALLOC_MAX_SIZE/PAGE_SIZE])
			panic("to_page_va called with invalid pageInfoPtr");
	//Get start VA of the page from the corresponding Page Info pointer
	int idxInPageInfoArr = (ptrPageInfo - pageBlockInfoArr);
	return dynAllocStart + (idxInPageInfoArr << PGSHIFT);
}

//==================================
// [2] GET PAGE INFO OF PAGE VA:
//==================================
__inline__ struct PageInfoElement * to_page_info(uint32 va)
{
	int idxInPageInfoArr = (va - dynAllocStart) >> PGSHIFT;
	if (idxInPageInfoArr < 0 || idxInPageInfoArr >= DYN_ALLOC_MAX_SIZE/PAGE_SIZE)
		panic("to_page_info called with invalid pa");
	return &pageBlockInfoArr[idxInPageInfoArr];
}

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
#ifdef FOS_KERNEL
struct ksemaphore DASemaphore;
#endif
//==================================
// [1] INITIALIZE DYNAMIC ALLOCATOR:
//==================================
bool is_initialized = 0;
void initialize_dynamic_allocator(uint32 daStart, uint32 daEnd)
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		assert(daEnd <= daStart + DYN_ALLOC_MAX_SIZE);
		is_initialized = 1;
	}
	//==================================================================================
	//==================================================================================
	//TODO: [PROJECT'25.GM#1] DYNAMIC ALLOCATOR - #1 initialize_dynamic_allocator
	dynAllocStart = daStart;
	dynAllocEnd = daEnd;

	int numOfPages = (daEnd - daStart)/PAGE_SIZE;

	// awl 7aga b3ml initialize lel pageBlockInfoArr
	// loop 3ala el pages kolaha w a5aly el block size 0 w el #freeBlocks 0 3ashan lesa fadyeen
	for (int i = 0; i < numOfPages; i++) {

			pageBlockInfoArr[i].block_size = 0;
			pageBlockInfoArr[i].num_of_free_blocks = 0;

			//a7ot kolo f el freePagesList 3ashan lesa kolo fady
			LIST_INSERT_TAIL(&freePagesList, &pageBlockInfoArr[i]);
	}

	// tany 7aga a3ml initialize lel freeBlockLists using el list_init helper function

		for (int i = 0; i < (LOG2_MAX_SIZE - LOG2_MIN_SIZE + 1); i++) {
			LIST_INIT(&freeBlockLists[i]);
		}

		//initialize el freePagesList list_init m4 naf3a fa initialize it manually
		freePagesList.lh_first = &pageBlockInfoArr[0];
		freePagesList.lh_last = &pageBlockInfoArr[numOfPages - 1];
		freePagesList.size = numOfPages;

	// bast5dm el semaphores 3ashan a3raf a7ot process f el blocked state law malhash makan a allocate fe
	#ifdef FOS_KERNEL
	init_ksemaphore(&DASemaphore, 0 , "DA Semaphore");
	#endif
	//Comment the following line
	//panic("initialize_dynamic_allocator() Not implemented yet");

}

//===========================
// [2] GET BLOCK SIZE:
//===========================
__inline__ uint32 get_block_size(void *va)
{
	//TODO: [PROJECT'25.GM#1] DYNAMIC ALLOCATOR - #2 get_block_size
	//b3ml casting leladdress 3ashan a3raf a compare it with el limits w at2aked eno valid
	uint32 address = (uint32)va;
	if (address < dynAllocStart || address>=dynAllocEnd){
		panic("Invalid Address");
	}

	//b3ml calculate lel pageNumber ely fe el block bta3y based on el address el given
	uint32 pageNumber = (address - dynAllocStart) / PAGE_SIZE;
	//ba get el block size men el pageNumber
	uint32 blockSize = pageBlockInfoArr[pageNumber].block_size;
	if(blockSize==0){
		cprintf("The function is called on a free page(index %d)\n",pageNumber);
	}

	return blockSize;

	//Comment the following line
	//panic("get_block_size() Not implemented yet");
}

//helper function 3amlaha lel rounding to 2 3ashan lazm kol size b3mlo rounding abl ma a3mlo allocate
uint32 round_to_power_of_2(uint32 size){
	//case 1 : el size a2al men DYN_ALLOC_MIN_BLOCK_SIZE ba return el 8bytes nafshom da as8ar size
	if (size <= DYN_ALLOC_MIN_BLOCK_SIZE ){
		return DYN_ALLOC_MIN_BLOCK_SIZE;
	}
	// case 2 : el size aktar men DYN_ALLOC_MAX_BLOCK_SIZE keda invalid aslan le block allocation
	if (size > DYN_ALLOC_MAX_BLOCK_SIZE ){
		return 0;
	}
	// case 3 : el size gowa el dynalloc fa a7seb el nearest power of 2 w babd2 men el min
	uint32 block = DYN_ALLOC_MIN_BLOCK_SIZE;
	while (block < size){
		block *= 2;
	}
	return block;
}

//helper function kant mawgooda f el test file betgeeb el index bta3 el given size
static inline uint8 IDX(uint32 size){
    size >>= LOG2_MIN_SIZE;
    int index = 0;
    while ((size >>= 1) != 0)
    {
        index++;
    }
    return index;
}

//===========================
// 3) ALLOCATE BLOCK:
//===========================
void *alloc_block(uint32 size)
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		assert(size <= DYN_ALLOC_MAX_BLOCK_SIZE);
	}
	//==================================================================================
	//==================================================================================
	//TODO: [PROJECT'25.GM#1] DYNAMIC ALLOCATOR - #3 alloc_block
	//ba check el size valid wala la
	if (size == 0){
		    return NULL;
	}

	// bageeb el actual size el ha3ml be allocation
	uint32 blockSize = round_to_power_of_2(size);
	//ba check eno valid tany
	if (blockSize == 0){
	    return NULL;
	}

	//bageeb el index bta3 el size 3ashan a3raf howa f anhy block size list
	uint32 index = IDX(blockSize);
	//ageeb el list bt3t el given size de el ha allocate feha
	struct BlockElement_List *myFreeList = &freeBlockLists[index];

	//case 1: fe block fady f el list ha allocate fe 3ala tool
	if(!LIST_EMPTY(myFreeList)){

		struct BlockElement *myBlock = LIST_FIRST(myFreeList);
		LIST_REMOVE(myFreeList,myBlock);


		struct PageInfoElement *pageInfo = to_page_info((uint32)myBlock);
		pageInfo->num_of_free_blocks--;

		return (void*)myBlock;
	}

	//case 2: el blockList bta3ty mafee4 feha block fady b el size bta3y fa ashoof page fadya w a2asmha b el size da list of blocks
		else if(LIST_EMPTY(myFreeList) && !LIST_EMPTY(&freePagesList)){
			// awl 7aga ageeb page fadya w ashelha men el freePagesList dee ely ha2smha
		    struct PageInfoElement *pageInfo = LIST_FIRST(&freePagesList);
		    LIST_REMOVE(&freePagesList, pageInfo);
		    // ageeb el va bta3 el page b el helper function
		    uint32 page_vadd = to_page_va(pageInfo);
		    // a get el page nafsaha men el kernel b el helper function
		    get_page((void*)page_vadd);
		    // ha2asm el page bt3ty equal sized blocks w a7othom f el freeBlocksList
		    int numBlocks = PAGE_SIZE / blockSize;
		    for (int i = 0; i < numBlocks; i++) {
		    	struct BlockElement *block_split = (struct BlockElement *)(page_vadd + i * blockSize);
		           LIST_INSERT_HEAD(myFreeList, block_split);
		    }
		    // a3ml update lel page el a2smtaha
		    pageInfo->block_size = blockSize;
		    pageInfo->num_of_free_blocks = numBlocks - 1;
		    // asheel el block men el free "b3ml allocate"
			struct BlockElement *myBlock = LIST_FIRST(myFreeList);
			LIST_REMOVE(myFreeList,myBlock);

			return (void*)myBlock;
		}
	//case 3: mafee4 free block wala free page , a5od awl akbar block mawgood
	else if(LIST_EMPTY(myFreeList) && LIST_EMPTY(&freePagesList)){
		//ashoof awl akbar block mawgood
		for (int i = index + 1; i <= (LOG2_MAX_SIZE - LOG2_MIN_SIZE); i++){
			//a3ml nafs process el allocate 3al block ely mawgood
			if(!LIST_EMPTY(&freeBlockLists[i])){
				struct BlockElement *myBlock = LIST_FIRST(&freeBlockLists[i]);
				LIST_REMOVE(&freeBlockLists[i],myBlock);

				struct PageInfoElement *pageInfo = to_page_info((uint32)myBlock);
				pageInfo->num_of_free_blocks--;

				return (void*)myBlock;
			}
		}

		//case 4(el bonus) : ba7ot el allocation f blocked state using el
		//semaphores l7d ma 7aga tefda y3mlha alloc b2a tany 3ala 7asab its case

		#ifdef FOS_KERNEL
		#if USE_KHEAP
		wait_ksemaphore(&DASemaphore);
		return alloc_block(size);
		#else
		return NULL;
		#endif
		#endif

	}

	return NULL;
}

	//TODO: [PROJECT'25.BONUS#1] DYNAMIC ALLOCATOR - block if no free block

//===========================
// [4] FREE BLOCK:
//===========================
void free_block(void *va)
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		assert((uint32)va >= dynAllocStart && (uint32)va < dynAllocEnd);
	}
	//==================================================================================
	//==================================================================================
	//TODO: [PROJECT'25.GM#1] DYNAMIC ALLOCATOR - #4 free_block

	//bageeb el page el feha el block
	uint32 page_vadd = (uint32)va;
	struct PageInfoElement *pageInfo = to_page_info(page_vadd);

	//bageeb el blockSize men el function
	uint32 blockSize = get_block_size(va);

	//bageeb el index bta3 el block
	uint32 index = IDX(blockSize);

	//b3ml insert lel block f el freeBlockLists 3ashan b2a fady
	struct BlockElement_List *myFreeList = &freeBlockLists[index];
	struct BlockElement *myBlock = (struct BlockElement *)va;
	LIST_INSERT_HEAD(myFreeList,myBlock);
	//b3ml update lel #freeBlocks
	pageInfo->num_of_free_blocks++;

	//law b3d ma 3amlt free el page kolaha ba2t fadya b3ml free lel page kolha
	uint32 maxNum = PAGE_SIZE / blockSize;
	if (pageInfo->num_of_free_blocks == maxNum){
		//babd2 men awl el page address "bast5dm el rounddown helper function
		uint32 pageStart = ROUNDDOWN((uint32)va, PAGE_SIZE);
		//basheel el blocks kolaha men el freeBlocksList 3ashan tb2a page kamla m4 mt2sma blocks
		for(int i=0 ; i<maxNum ; i++){
			myBlock = (struct BlockElement *)(pageStart + i * blockSize);
			LIST_REMOVE(myFreeList,myBlock);
		}
		//barg3 el page lel frame w update el pageinfo
		return_page((void*)pageStart);
		pageInfo->block_size = 0;
		pageInfo->num_of_free_blocks = 0;
		//arg3 el page lel freePageList
		LIST_INSERT_HEAD(&freePagesList, pageInfo);
	}
	//da lel bonus lama page aw block yefdo ye4eel el blocked state
	#ifdef FOS_KERNEL
	#if USE_KHEAP
	signal_ksemaphore(&DASemaphore);
	#endif
	#endif
	//panic("free_block() Not implemented yet");
}
//===============================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//

//===========================
// [1] REALLOCATE BLOCK:
//===========================
void *realloc_block(void* va, uint32 new_size)
{
	//TODO: [PROJECT'25.BONUS#2] KERNEL REALLOC - realloc_block

	//law el va null yb2a mafee4 aslan block allocated a3ml allocate
	//law el size 0 b3ml free 3ashan mafee4 size asht8al 3aleh
	if (va == NULL){
		return alloc_block(new_size);
	}else if (new_size ==0){
		free_block(va);
		return NULL;
	}
		uint32 old_size = get_block_size(va);
		uint32 old_block_size = round_to_power_of_2(old_size);
		uint32 new_block_size = round_to_power_of_2(new_size);
		//law el newsize ad aw as8ar men el adeem a5aly allocated fe zy ma howa
		// law as8ar byb2a 3ando bas extra space bas baseebo allocated
		if (new_block_size <= old_block_size){
			return va;
		}
		//law el size akbar men el adeem b3mlo allocate f block tany
		else if (new_block_size > old_block_size){
			// a3ml allocate b el new size w el alloc_block bthandle el cases
			void *new_vadd = alloc_block(new_block_size);
			// law ma3rf4 y allocate return null
			if (new_vadd == NULL){
				return NULL;
			}
			// b3ml copy lel old block a7oto f el new block b el size el gedeed
			memcpy(new_vadd,va,old_size);
			// asheel el block el adeem
			free_block(va);
			return new_vadd;
		}
		return NULL;

		//panic("realloc_block() Not implemented yet");
	//panic("realloc_block() Not implemented yet");
}
