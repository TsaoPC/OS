#define _POSIX_C_SOURCE 200112L /* Or higher */
#include <unistd.h>
#include <stdlib.h>
#include <bits/getopt_core.h>
#include <string.h> // strtok
#include <sched.h> // for sched_getcpu()
#include <pthread.h>
#include <stdio.h>
#include <math.h>
#include <locale.h>

void *thread_func(void *arg);
double busy_wait(double duration);

pthread_barrier_t barrier;
typedef struct {
    int thread_id;
    double worktime;
} thread_arg_t;

int main(int argc, char* argv[] ) {
    /* 1. Parse program arguments */
    int ch, num_thread=0,i=0,c=0;
    double time=0.0;
    char* policy_str1 = NULL;
    char* priority_str1 = NULL;
    char* policy[20];
    char policy_str2[30];
    char priority_str2[30];
    int priority[30]; 
    while((ch = getopt(argc, argv, "n:t:s:p:")) != -1){
        switch(ch){

            case 'n':
                num_thread = atoi( optarg );
                //printf("arg n = %d\n", num_thread);
                break;
            case 't':
                time = atof(optarg);
                //printf("arg t = %f\n", time);
                break;
            case 's':
                policy_str1 = optarg;
                strncpy(policy_str2, policy_str1, sizeof(policy_str2));
                policy_str2[sizeof(policy_str2) - 1] = '\0'; 
                //printf("arg s = %s\n", policy);
                const char* d = ",";
                char *p;
                i = 0;
                p = strtok(policy_str2, d);
                while (p != NULL) {
                    policy[i] = p;
                    i++;
                    p = strtok(NULL, d);		   
                }
                break;
            case 'p':
                priority_str1 = optarg;
                strncpy(priority_str2, priority_str1, sizeof(priority_str2));
                priority_str2[sizeof(priority_str2) - 1] = '\0'; 
                //printf("arg s = %s\n", priority);
                const char* de = ",";
                char *ptr;
                c = 0;
                ptr = strtok(priority_str2, de);
                
                while (ptr != NULL) {
                   
                    priority[c] = atoi(ptr);
                    //printf("%d\n", priority[i]);
                    c++; 
                    ptr = strtok(NULL, d);		   
                }
                
                break;

        }
        
    }
    /* 2. Create <num_threads> worker threads */
    pthread_t* threads = malloc(num_thread * sizeof(pthread_t));
    pthread_attr_t *attr = (pthread_attr_t *)malloc(num_thread * sizeof(pthread_attr_t));
    int* thread_ids = malloc(num_thread * sizeof(int));
    if (!threads || !thread_ids) {
        printf("Memory allocation failed.\n");
        return EXIT_FAILURE;
    }

    pthread_barrier_init(&barrier, NULL, num_thread);
    /* 3. Set CPU affinity */
    int cpu_id = 1; // set thread to cpu0
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);
    struct sched_param param[5];
    thread_arg_t Thread_arg[num_thread];
    
    for (int i = 0; i < num_thread; i++) {
        thread_ids[i] = i;
        pthread_attr_init(&attr[i]);
        /* 4. Set the attributes to each thread */

        
        //set affinity
        if (pthread_attr_setaffinity_np(&attr[i], sizeof(cpuset), &cpuset) != 0) {
            printf( "Failed to set CPU affinity for thread %d.\n", i);
            free(threads);
            free(thread_ids);
            return EXIT_FAILURE;
        }
        
        //printf("priority = %d\n", priority[i]);
        //set policy and priority.
        
        
        if(strcmp(policy[i], "FIFO" ) == 0){; 
            param[i].sched_priority = priority[i]; 
            if (pthread_attr_setschedpolicy(&attr[i], SCHED_FIFO) != 0) {
                printf("SCHED_FIFO set failed");
                perror("pthread_attr_setschedpolicy");
                return EXIT_FAILURE;
            }
            //printf("SCHED_FIFO set succ\n");
            if (pthread_attr_setschedparam(&attr[i], &param[i]) != 0) {
                perror("pthread_attr_setschedparam");
                return EXIT_FAILURE;
            }
        }
        else if(strcmp(policy[i], "NORMAL" ) == 0){
            if (pthread_attr_setschedpolicy(&attr[i], SCHED_OTHER) != 0) {
                perror("pthread_attr_setschedpolicy");
                return 1;
            }

        }
        
        //creat thread
        
        Thread_arg[i].thread_id = thread_ids[i];
        Thread_arg[i].worktime = time;

        if (pthread_attr_setinheritsched(&attr[i],PTHREAD_EXPLICIT_SCHED) != 0) {
            fprintf(stderr, "Failed to set inherit %d.\n", i);
            free(threads);
            free(thread_ids);
            return EXIT_FAILURE;
        }
        //int policy2;
        //pthread_attr_getschedpolicy (&attr[i], &policy2);
        //printf("Thread %d running with policy: %d, priority: %d in main.\n", i, policy2, param[i].sched_priority);
        if (pthread_create(&threads[i], &attr[i], thread_func, &Thread_arg[i]) != 0) {
            
            fprintf(stderr, "Failed to create thread %d.\n", i);
            free(threads);
            free(thread_ids);
            return EXIT_FAILURE;
        }

        
        
    }
    /* 5. Start all threads at once */
    
    /* 6. Wait for all threads to finish  */
    for (int i = 0; i < num_thread; i++) {
        pthread_join(threads[i], NULL);
        
    }
    pthread_barrier_destroy(&barrier);

    

    free(threads);
    free(thread_ids);
    return 0;
}


double busy_wait(double duration) {
    struct timespec start_time, current_time;
    double elapsed_time = 0.0;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &start_time);
    while (elapsed_time < duration) {
        volatile double x = 0.0;
        for (int i = 0; i < 10000000; i++) {
            x += 1;
        }
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &current_time);
        
        elapsed_time = (current_time.tv_sec - start_time.tv_sec) +  (current_time.tv_nsec - start_time.tv_nsec) / 1e9; //sec + micro_sec 
    }
    return elapsed_time;
}



void *thread_func(void *arg)
{
    thread_arg_t *tmp = (thread_arg_t*)arg;
    //int policy;
    //struct sched_param param;   
    //pthread_getschedparam(pthread_self(), &policy, &param);
    //printf("Thread %d running with policy: %d, priority: %d\n", ((thread_arg_t *)arg)->thread_id, policy, param.sched_priority);
    /* 1. Wait until all threads are ready */
    
    pthread_barrier_wait(&barrier);
    int tmp_thread_id = tmp->thread_id;
    int tmp_worktime = tmp->worktime;
    
    /* 2. Do the task */ 
    for (int i = 0; i < 3; i++) {
        printf("Thread %d is starting\n",tmp_thread_id);
        /* Busy for <time_wait> seconds */
        busy_wait(tmp_worktime);
        
    }
    /* 3. Exit the function  */
    return NULL;
}