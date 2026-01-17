#include <inc/memlayout.h>
#include "shared_memory_manager.h"

#include <inc/mmu.h>
#include <inc/error.h>
#include <inc/string.h>
#include <inc/assert.h>
#include <inc/queue.h>
#include <inc/environment_definitions.h>

#include <kern/proc/user_environment.h>
#include <kern/trap/syscall.h>
#include "kheap.h"
#include "memory_manager.h"

//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//

//===========================
// [1] INITIALIZE SHARES:
//===========================
//Initialize the list and the corresponding lock
void sharing_init()
{
#if USE_KHEAP
	LIST_INIT(&AllShares.shares_list) ;
	init_kspinlock(&AllShares.shareslock, "shares lock");
	//init_sleeplock(&AllShares.sharessleeplock, "shares sleep lock");
#else
	panic("not handled when KERN HEAP is disabled");
#endif
}

//=========================
// [2] Find Share Object:
//=========================
//Search for the given shared object in the "shares_list"
//Return:
//	a) if found: ptr to Share object
//	b) else: NULL
struct Share* find_share(int32 ownerID, char* name)
{
#if USE_KHEAP
	struct Share * ret = NULL;
	bool wasHeld = holding_kspinlock(&(AllShares.shareslock));
	if (!wasHeld)
	{
		acquire_kspinlock(&(AllShares.shareslock));
	}
	{
		struct Share * shr ;
		LIST_FOREACH(shr, &(AllShares.shares_list))
		{
			//cprintf("shared var name = %s compared with %s\n", name, shr->name);
			if(shr->ownerID == ownerID && strcmp(name, shr->name)==0)
			{
				//cprintf("%s found\n", name);
				ret = shr;
				break;
			}
		}
	}
	if (!wasHeld)
	{
		release_kspinlock(&(AllShares.shareslock));
	}
	return ret;
#else
	panic("not handled when KERN HEAP is disabled");
#endif
}

//==============================
// [3] Get Size of Share Object:
//==============================
int size_of_shared_object(int32 ownerID, char* shareName)
{
	// This function should return the size of the given shared object
	// RETURN:
	//	a) If found, return size of shared object
	//	b) Else, return E_SHARED_MEM_NOT_EXISTS
	//
	struct Share* ptr_share = find_share(ownerID, shareName);
	if (ptr_share == NULL)
		return E_SHARED_MEM_NOT_EXISTS;
	else
		return ptr_share->size;

	return 0;
}
//===========================================================


//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

//=====================================
// [1] Alloc & Initialize Share Object:
//=====================================
//Allocates a new shared object and initialize its member
//It dynamically creates the "framesStorage"
//Return: allocatedObject (pointer to struct Share) passed by reference
struct Share* alloc_share(int32 ownerID, char* shareName, uint32 size, uint8 isWritable)
{
#if USE_KHEAP
	acquire_kspinlock(&AllShares.shareslock);
	if(shareName==NULL){
		panic("shareName is NULL!!");
	}
	if(size<0){
			panic("size is less than zero!");
	}

	int32 actual_size = ROUNDUP(size, PAGE_SIZE);

	struct Share *firstElement = LIST_FIRST(&AllShares.shares_list);

	while(firstElement != NULL){

		if(!strncmp(firstElement->name,shareName,64)){
			release_kspinlock(&AllShares.shareslock);
			return NULL;
		}

		firstElement = LIST_NEXT(firstElement);

	}

	uint32 ShareSize = sizeof(struct Share);
	struct Share *ShareElement = kmalloc(ShareSize);
	if(ShareElement == NULL){
		release_kspinlock(&AllShares.shareslock);
		return NULL;
	}

	ShareElement->ID = ((uint32)ShareElement) & 0x7FFFFFFF;
	ShareElement->references = 1;
	ShareElement->isWritable = isWritable;
	ShareElement->ownerID = ownerID;
	ShareElement->size = actual_size;
	strncpy(ShareElement->name, shareName, 64);

	uint32 num_of_pages = actual_size / PAGE_SIZE;
	uint32 frameSize = sizeof(struct FrameInfo*);

	ShareElement->framesStorage = kmalloc(num_of_pages * frameSize);
	memset(ShareElement->framesStorage,0,num_of_pages * frameSize);
	if(ShareElement->framesStorage == NULL){
		kfree(ShareElement);
		release_kspinlock(&AllShares.shareslock);
		return NULL;
	}




	release_kspinlock(&AllShares.shareslock);

	return ShareElement;

	//panic("alloc_share() is not implemented yet...!!");
#else
	panic("needs USE KHEAP");
#endif
}


//=========================
// [4] Create Share Object:
//=========================
int create_shared_object(int32 ownerID, char* shareName, uint32 size, uint8 isWritable, void* virtual_address)
{
#if USE_KHEAP
	//TODO: [PROJECT'25.IM#3] SHARED MEMORY - #3 create_shared_object
	//Your code is here
	//Comment the following line
	//panic("create_shared_object() is not implemented yet...!!");

	struct Env* myenv = get_cpu_proc(); //The calling environment
	// bacheck lw kant shared already
	if(find_share(ownerID , shareName) != NULL){
		return E_SHARED_MEM_EXISTS;
	}
	// awl step allocate + check lw msh mawgoda
	struct Share *sharedElement = alloc_share(ownerID , shareName , size ,isWritable );
	if (sharedElement == NULL){
		return E_NO_SHARE;
	}
	sharedElement->ID = (uint32)virtual_address & 0x7FFFFFFF;

	// a3mlha insert fel shares list
	acquire_kspinlock(&AllShares.shareslock);
	LIST_INSERT_HEAD(&AllShares.shares_list,sharedElement);
	release_kspinlock(&AllShares.shareslock);

	//allocate frames le kol el pages elly elshared hyhtagha
	int32 actual_size = ROUNDUP(size, PAGE_SIZE);
	uint32 num_of_pages = actual_size / PAGE_SIZE;
	struct FrameInfo *frame = NULL;
	uint32 va = (uint32)virtual_address;
	// value t check el frame allocated wala la (0: allocated , ba set it b 1: not allocated)
	int allocated = 0;
	for (int i=0 ; i<num_of_pages; i++){
		//ba allocate frame le kol page
		allocated = allocate_frame(&frame);
		// lw hasal moshkla hakhrog mn el loop
		if (allocated != 0 || frame == NULL){
			allocated = 1;
			break;
		}
		//lw allocated bahot el frame elly et3ml fe pointers el framesStorage
		sharedElement->framesStorage[i] = frame;
		uint32 perm = PERM_PRESENT | PERM_USER;
		if (myenv->env_id == ownerID) {
		    perm |= PERM_WRITEABLE;   // creator always writable
		} else if (isWritable) {
		    perm |= PERM_WRITEABLE;   // others only writable if shared object is writable
		}

		//Map the frames in va
		int map_ret= map_frame(myenv->env_page_directory,frame,va,perm);
		//check en el map lw mat3mlsh sah fa ha free w haaml el allocated bardo b 1 3lshan a free el space mn el kernel
		if(map_ret<0){
			free_frame(frame);
			sharedElement->framesStorage[i] = NULL;
			allocated= 1;
			break;
		}
		va+=PAGE_SIZE;
	}
		//lw msh allocated
	if (allocated == 1){
		//lazm a3ml ll va reset 3lshan ageeb awl wa7d kont bad2t mn 3ando mapping
		va = (uint32)virtual_address;
		for (int i=0 ; i<num_of_pages ; i++){
			//lw elframesStorage kan already fe frames bs hasal moshkla fe allocation
			//yb'a lazem amsah kol haga mn el frame list w kernel bardo
			if(sharedElement->framesStorage[i] != NULL){
				unmap_frame(myenv->env_page_directory, va);
				free_frame(sharedElement->framesStorage[i]);
				sharedElement->framesStorage[i] = NULL;
			}
			va+=PAGE_SIZE;
		}
		//bashel element mn elshares list
		acquire_kspinlock(&AllShares.shareslock);
		LIST_REMOVE(&AllShares.shares_list,sharedElement);
		release_kspinlock(&AllShares.shareslock);

		//bafdy elspace elly kan wakhdo el array bta3o wel element nafso
		kfree(sharedElement->framesStorage);
		kfree(sharedElement);

		return E_NO_SHARE;
	}

	return (int)sharedElement->ID;



	// This function should create the shared object at the given virtual address with the given size
	// and return the ShareObjectID
	// RETURN:
	//	a) ID of the shared object (its VA after masking out its msb) if success
	//	b) E_SHARED_MEM_EXISTS if the shared object already exists
	//	c) E_NO_SHARE if failed to create a shared object
#else
	panic("needs USE KHEAP");
#endif
}

//======================
// [5] Get Share Object:
//======================
int get_shared_object(int32 ownerID, char* shareName, void* virtual_address)
{
#if USE_KHEAP
	//TODO: [PROJECT'25.IM#3] SHARED MEMORY - #5 get_shared_object
	//Your code is here
	//Comment the following line
	//panic("get_shared_object() is not implemented yet...!!");

	struct Env* myenv = get_cpu_proc(); //The calling environment

	if(shareName==NULL){
		panic("shareName is null!!");
	}

	//lazm a3ml round down lel va 3asha yb2a 3and bdayt el frame aw el page
	uint32 StartVA = (uint32) virtual_address;
	StartVA = ROUNDDOWN(StartVA, PAGE_SIZE);

	//bageeb el shared object ely el process bt3ty hat3ml map lel frames bt3to
	struct Share* SharedObj = find_share(ownerID,shareName);

	if(SharedObj==NULL){

		return E_SHARED_MEM_NOT_EXISTS;

	}

	//ba get number of frames men el size bta3 el object
	//w da byb2a already mawgood w etzabat(round up) men el alloc_share
	uint32 num_of_frames = SharedObj->size/PAGE_SIZE;
	//m7tag a check el permissions bt3t el frame writeable wala la w ba check mara wa7da f el awal
	//3ashan el mafrood byb2a ya ema kolohom writeable aw kolo
	uint32 perms = PERM_PRESENT | PERM_USER | PERM_UHPAGE;
	if (SharedObj->isWritable)
	    perms |= PERM_WRITEABLE;


	//b3ml currentVA 3ashan yfdal 3andy el startVA a3ml clean be maslan
	//aw law e7tagto f ay 7aga tanya maykon4 7asalo overwrite

	uint32 currentVA = StartVA;

	//counter l kam frame et3amlo map w byzeed bas law 7asal succeed

	uint32 mapped_count = 0;
	for(int i=0; i<num_of_frames; i++){

		int mp = map_frame(myenv->env_page_directory,SharedObj->framesStorage[i],currentVA,perms);

		if (mp != 0) {

		            uint32 cleanup_va = StartVA;
		            for (int j = 0; j < mapped_count; j++) {
		                unmap_frame(myenv->env_page_directory, cleanup_va);
		                cleanup_va += PAGE_SIZE;
		            }
		            return E_NO_SHARE;
		}
		mapped_count++;
		currentVA += PAGE_SIZE;
	}
	//increase el refrences 3ashan de el bt7aded kam process 3amla share
	//el refrences global lazm locks

	acquire_kspinlock(&AllShares.shareslock);
	    SharedObj->references++;
	release_kspinlock(&AllShares.shareslock);

	//masking el ID da required f el slides

	SharedObj->ID = ((uint32)SharedObj) & 0x7FFFFFFF;

	//law succeeded ba return el id

	return SharedObj->ID;

	// 	This function should share the required object in the heap of the current environment
	//	starting from the given virtual_address with the specified permissions of the object: read_only/writable
	// 	and return the ShareObjectID
	// RETURN:
	//	a) ID of the shared object (its VA after masking out its msb) if success
	//	b) E_SHARED_MEM_NOT_EXISTS if the shared object is not exists
#else
	panic("needs USE KHEAP");
#endif
}
//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//
//=========================
// [1] Delete Share Object:
//=========================
//delete the given shared object from the "shares_list"
//it should free its framesStorage and the share object itself
void free_share(struct Share* ptrShare)
{
#if USE_KHEAP
	//TODO: [PROJECT'25.BONUS#5] EXIT #2 - free_share
	bool wasHeld = holding_kspinlock(&(AllShares.shareslock));
	if (!wasHeld){
		acquire_kspinlock(&(AllShares.shareslock));
	}

	LIST_REMOVE(&AllShares.shares_list,ptrShare);
	kfree(ptrShare->framesStorage);
	kfree(ptrShare);

	if (!wasHeld){
		release_kspinlock(&(AllShares.shareslock));
	}
	//panic("free_share() is not implemented yet...!!");
#endif
}


//=========================
// [2] Free Share Object:
//=========================
int delete_shared_object(int32 sharedObjectID, void *startVA)
{
	//TODO: [PROJECT'25.BONUS#5] EXIT #2 - delete_shared_object
#if USE_KHEAP
	struct Env* myenv = get_cpu_proc(); //The calling environment

	//lock 3ashan sha8ala 3al shares list w de global l kaza process
	bool wasHeld = holding_kspinlock(&(AllShares.shareslock));
	if (!wasHeld){
		acquire_kspinlock(&(AllShares.shareslock));
	}

	//step 1
	struct Share *firstElement = LIST_FIRST(&AllShares.shares_list);
	struct Share *deleteElement = NULL;
	while(firstElement != NULL){

		if(firstElement->ID==sharedObjectID){
			deleteElement = firstElement;
			break;
		}

			firstElement = LIST_NEXT(firstElement);

	}
	//failed case
	if(deleteElement==NULL){
		if (!wasHeld){
			release_kspinlock(&(AllShares.shareslock));
		}
		return E_SHARED_MEM_NOT_EXISTS;
	}
	//release after searching the shares list m4 m7taga afdal b el lock f unmapping el frames
	if (!wasHeld){
		release_kspinlock(&(AllShares.shareslock));
	}

	//step 2
	uint32 num_of_frames = deleteElement->size/PAGE_SIZE;

	for(int i=0; i<num_of_frames; i++){
		unmap_frame(myenv->env_page_directory,(uint32)startVA + i*PAGE_SIZE);
	}
	//lazm ashoof fe one or more page tables fa ba loop 3al range kolo

	uint32 currentVA = (uint32)startVA;
	uint32 endVA = currentVA + deleteElement->size;

	for(uint32 i=currentVA; i<endVA; i+=PTSIZE){

		uint32 *ptrPageTable = NULL;
		get_page_table(myenv->env_page_directory,i,&ptrPageTable);
		//assue eno empty w a check law fe 7ata law one table entry not zero keda not empty
		int isEmpty = 1;
		if(ptrPageTable!=NULL){
			for(int j=0; j<1024; j++){
				if(ptrPageTable[j]!=0){
					isEmpty = 0;
					break;
				}
			}

		}
		if(isEmpty==1){
			//helper function bt set el page table entry f el page directory to NULL
			//da aken el page table etmas7
			pd_clear_page_dir_entry(myenv->env_page_directory, i);
		}
	}
	//step 4
	if (!wasHeld){
		acquire_kspinlock(&(AllShares.shareslock));
	}
	deleteElement->references--;
	if (!wasHeld){
		release_kspinlock(&(AllShares.shareslock));
	}
	//step5
	if(deleteElement->references==0){
		free_share(deleteElement);
	}

	tlbflush();

	return 0;

	// This function should free (delete) the shared object from the User Heap of the current environment
	// If this is the last shared env, then the "frames_store" should be cleared and the shared object should be deleted
	// RETURN:
	//	a) 0 if success
	//	b) E_SHARED_MEM_NOT_EXISTS if the shared object is not exists

	// Steps:
	//	1) Get the shared object from the "shares" array (use get_share_object_ID())
	//	2) Unmap it from the current environment "myenv"
	//	3) If one or more table becomes empty, remove it
	//	4) Update references
	//	5) If this is the last share, delete the share object (use free_share())
	//	6) Flush the cache "tlbflush()"
#else
	panic("needs USE KHEAP");
#endif
}
