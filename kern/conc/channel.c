/*
 * channel.c
 *
 *  Created on: Sep 22, 2024
 *      Author: HP
 */
#include "channel.h"
#include <kern/proc/user_environment.h>
#include <kern/cpu/sched.h>
#include <inc/string.h>
#include <inc/disk.h>

//===============================
// 1) INITIALIZE THE CHANNEL:
//===============================
// initialize its lock & queue
void init_channel(struct Channel *chan, char *name)
{
	strcpy(chan->name, name);
	init_queue(&(chan->queue));
}

//===============================
// 2) SLEEP ON A GIVEN CHANNEL:
//===============================
// Atomically release lock and sleep on chan.
// Reacquires lock when awakened.
// Ref: xv6-x86 OS code
void sleep(struct Channel *chan, struct kspinlock *lk)
{
#if USE_KHEAP
	// elawl hold the global lock
	acquire_kspinlock(&ProcessQueues.qlock);
	// awl haga a release abl el blocking
	release_kspinlock(lk);
	//bageb el ruuning procces w ahotaha fel channel (blocked) queue
	struct Env *cur_env = get_cpu_proc();
	cur_env->channel=chan;
	//not actual blocking bs b3'yr el state bta3tha
	cur_env->env_status=ENV_BLOCKED;
	enqueue(&chan->queue, cur_env);
	// hena actual blocking + baroh 3al next ready process
	sched();
	//khalst modifying fa ba release global lock
	release_kspinlock(&ProcessQueues.qlock);

    //acquire lk 3alshan a start new process
	acquire_kspinlock(lk);

	//Comment the following line
	//panic("sleep() is not implemented yet...!!");

#else
    panic("needs USE KHEAP");
#endif
}

//==================================================
// 3) WAKEUP ONE BLOCKED PROCESS ON A GIVEN CHANNEL:
//==================================================
// Wake up ONE process sleeping on chan.
// The qlock must be held.
// Ref: xv6-x86 OS code
// chan MUST be of type "struct Env_Queue" to hold the blocked processes
void wakeup_one(struct Channel *chan)
{
#if USE_KHEAP
	acquire_kspinlock(&ProcessQueues.qlock);
	//bakhod awel process mn el channel queue
	struct Env *awakend_env=dequeue(&chan->queue);
	if(awakend_env){
	awakend_env->channel = NULL;
	//mark its status as ready
	awakend_env->env_status=ENV_READY;
	//hena check 3al priority enha within range
	int prio = awakend_env->priority;
	if (prio < 0 || prio >= num_of_ready_queues){
	    panic("wakeup_one: invalid priority");
	}
	//then add to the ready queues according to its priority
	 enqueue(&ProcessQueues.env_ready_queues[awakend_env->priority],awakend_env);
	}
	release_kspinlock(&ProcessQueues.qlock);

#else
    panic("needs USE KHEAP");
#endif
}

//====================================================
// 4) WAKEUP ALL BLOCKED PROCESSES ON A GIVEN CHANNEL:
//====================================================
// Wake up all processes sleeping on chan.
// The queues lock must be held.
// Ref: xv6-x86 OS code
// chan MUST be of type "struct Env_Queue" to hold the blocked processes

void wakeup_all(struct Channel *chan)
{
#if USE_KHEAP
	//same as wakeup one but to all processes in the channel queue
	acquire_kspinlock(&ProcessQueues.qlock);
	struct Env *awakend_env=NULL;
	while ((awakend_env = dequeue(&chan->queue)) != NULL) {
		awakend_env->channel = NULL;
		awakend_env->env_status=ENV_READY;
		int prio = awakend_env->priority;
		if (prio < 0 || prio >= num_of_ready_queues){
			    panic("wakeup_one: invalid priority");
			}
		enqueue(&ProcessQueues.env_ready_queues[awakend_env->priority],awakend_env);
	}
	release_kspinlock(&ProcessQueues.qlock);

#else
    panic("needs USE KHEAP");
#endif
}
