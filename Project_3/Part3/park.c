#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/fcntl.h>
#include <sys/wait.h>


//command line options, set to defaults
int n = 10;
int c = 2;
int p = 2;
int w = 1;
int r = 1;
int t = 30;
int j = 3;

time_t start_time;


pthread_mutex_t *load_mutex;// = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t *unload_mutex;// = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t *board_mutex;// = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t *ticket_mutex;// = mmap(NULL, sizeof(pthread_mutex_t), );

//pthread_cond_t load_queue_full;
//load_queue_full = PTHREAD_COND_INITIALIZER;

int loading_car = -1;
int unloading_car = -1;
int *loading_passengers;
int space_left = 0;
int passengers_in_unloading_car = 0;
//int ready_to_leave = 0;
int wait_start = 0;


int current_time()
{
    return (int)(time(NULL) - start_time);
}

typedef struct
{
    int *ids;
    int head;
    int size;
    int capacity;
} Queue;

Queue *init_queue(int capacity)
{
    Queue *q = mmap(NULL, sizeof(Queue), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    q->ids = mmap(NULL, sizeof(int) * capacity, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    q->head = 0;
    q->size = 0;
    q->capacity = capacity;
    return q;
}

void free_queue(Queue *q)
{
    munmap(q->ids, sizeof(int) * q->capacity);
    munmap(q, sizeof(Queue));
}

int queue_full(Queue *q)
{
    if (q->size == q->capacity) return 1;
    else return 0;
}

int dequeue(Queue *q)
{
    if (q->size == 0) return -1;
    else
    {
        int id = q->ids[q->head];
        q->size -= 1;
        q->head = (q->head + 1) % q->capacity;
        return id;
    }
}

int enqueue(Queue *q, int id)
{
    if (queue_full(q)) return -1;
    else
    {
        q->ids[(q->head + q->size) % q->capacity] = id;
        q->size += 1;
    }
    return 0;
}

int peek(Queue *q)
{
    if (q->size == 0) return -1;
    else
    {
        return q->ids[q->head];
    }
}

//various required queues
Queue *load_queue;
Queue *board_queue;
Queue *unload_queue;
Queue *ticket_queue;

void *passenger_thread(void *arg)
{
    int id = ((int)arg);
    //int exploring = 1;
    //int in_ticket_queue = 0;
    int assigned_car = -1;
    printf("[Time: %d] Passenger %d entered the park\n", current_time(), id);

    while (current_time() <= t)
    {
        printf("[Time: %d] Passenger %d is exploring the park\n", current_time(), id);
        sleep((rand() % 10) + 1); //explore park for random time 1-10 seconds

        if(current_time() > t) break;
        printf("[Time: %d] Passenger %d finished exploring, entering the ticket booth\n", current_time(), id);
        pthread_mutex_lock(ticket_mutex);
        printf("[Time: %d] Passenger %d entering the ticket queue\n", current_time(), id);
        enqueue(ticket_queue, id);
        //printf("[Time: %d] Passenger %d entering the ticket queue\n", current_time(), id);
        //exploring = 0;
        //in_ticket_queue = 1;
        pthread_mutex_unlock(ticket_mutex);

        //wait until at front of ticket queue and there is space in the boarding queue
        while (peek(ticket_queue) != id) if(current_time() > t) break;
        while (queue_full(board_queue)) if(current_time() > t) break;
        if(current_time() > t) break;
        printf("[Time: %d] Passenger %d acquired a ticket\n", current_time(), id);

        //leave ticket queue and enter boarding queue
        pthread_mutex_lock(board_mutex);
        pthread_mutex_lock(ticket_mutex);
        //printf("[Time: %d] Passenger %d has entered the ride queue\n", current_time(), id);
        enqueue(board_queue, dequeue(ticket_queue));
        pthread_mutex_unlock(board_mutex);
        pthread_mutex_unlock(ticket_mutex);
        printf("[Time: %d] Passenger %d has entered the ride queue\n", current_time(), id);

        //wait until at front of boarding queue
        while (peek(board_queue) != id) if(current_time() > t) break;
        while (current_time() <= t) //try to board until time runs out
        {
            pthread_mutex_lock(board_mutex);
            pthread_mutex_lock(load_mutex);
            if (space_left > 0)
            {
                loading_passengers[p - space_left] = dequeue(board_queue);
                assigned_car = loading_car;
                //printf("[Time: %d] Passenger %d is boarding\n", current_time(), id);
                if (space_left == p)
                {
                    wait_start = current_time();
                }
                space_left -= 1;
                pthread_mutex_unlock(board_mutex);
                pthread_mutex_unlock(load_mutex);
                break;
            }
            pthread_mutex_unlock(board_mutex);
            pthread_mutex_unlock(load_mutex);
        }
        if(current_time() > t) break;
        printf("[Time: %d] Passenger %d is boarding\n", current_time(), id);
        while (unloading_car != assigned_car) if(current_time() > t) break;
        if(current_time() > t) break;
        pthread_mutex_lock(unload_mutex);
        //printf("[Time: %d] Passenger %d unboarded\n", current_time(), id);
        //printf("[Time: %d] Passenger %d unboarding from car %d\n", current_time(), id, assigned_car);

        passengers_in_unloading_car -= 1;
        assigned_car = -1;
        //printf("[Time: %d] Passenger %d unboarded\n", current_time(), id);
        pthread_mutex_unlock(unload_mutex);
        printf("[Time: %d] Passenger %d unboarded\n", current_time(), id);
    }
    return NULL;
}

void run()
{
    sleep(r);
}

void *car_thread(void *arg)
{
    int id = ((int)arg);
    //int *loaded_passengers = malloc(sizeof(int) * p);
    int boarded_passengers = 0;
    pthread_mutex_lock(load_mutex);
    enqueue(load_queue, id);
    pthread_mutex_unlock(load_mutex);
    while (current_time() <= t)
    {
        //pthread_mutex_lock(load_mutex);
        //enqueue(load_queue, id);
        //pthread_mutex_unlock(load_mutex);
        while (peek(load_queue) != id) if(current_time() > t) break;
        if(current_time() > t) break;
        pthread_mutex_lock(load_mutex);
        //printf("[Time: %d] Car %d invoked load()\n", current_time(), id);
        loading_car = id;
        int i;
        for (i = 0; i < p; i++)
        {
            loading_passengers[i] = -1;
        }
        space_left = p;
        //dequeue(load_queue);
        pthread_mutex_unlock(load_mutex);
        printf("[Time: %d] Car %d invoked load()\n", current_time(), id);
        while (space_left == p) if(current_time() > t) break; //wait until a passenger is in to start trying to leave
        while (((current_time() - wait_start) < w) && (current_time() <= t))
        {
            if (space_left == 0) break;
        }
        if(current_time() > t) break;
        if ((current_time() - wait_start) >= w) printf("[Time: %d] Car %d waiting period expired\n", current_time(), id);

        pthread_mutex_lock(load_mutex);
        pthread_mutex_lock(unload_mutex);
        boarded_passengers = p - space_left;
        loading_car = -1;
        for (i = 0; i < p; i++)
        {
            loading_passengers[i] = -1;
        }
        space_left = 0;
        enqueue(unload_queue, id);
        dequeue(load_queue);
        //printf("[Time: %d] Car %d has departed to ride\n", current_time(), id);
        pthread_mutex_unlock(load_mutex);
        pthread_mutex_unlock(unload_mutex);
        if(current_time() > t) break;
        printf("[Time: %d] Car %d has departed to ride\n", current_time(), id);
        //printf("[Time: %d] Car %d has departed to ride\n", current_time(), id);
        run();
        while (peek(unload_queue) != id || loading_car != -1) if(current_time() > t) break;
        if(current_time() > t) break;
        pthread_mutex_lock(unload_mutex);
        passengers_in_unloading_car = boarded_passengers;
        unloading_car = id;
        //printf("[Time: %d] Car %d has returned from the ride\n", current_time(), id);
        //printf("[Time: %d] Car %d has invoked unload()\n", current_time(), id);
        pthread_mutex_unlock(unload_mutex);
        printf("[Time: %d] Car %d has returned from the ride\n", current_time(), id);
        printf("[Time: %d] Car %d has invoked unload()\n", current_time(), id);

        while (passengers_in_unloading_car > 0) { if(current_time() > t) break; }
        if(current_time() > t) break;
        pthread_mutex_lock(load_mutex);
        pthread_mutex_lock(unload_mutex);
        enqueue(load_queue, dequeue(unload_queue));
        unloading_car = -1;
        pthread_mutex_unlock(load_mutex);
        pthread_mutex_unlock(unload_mutex);
    }
    //free(loaded_passengers);
    return NULL;
}

void usage(char *exe_name)
{
    printf("%s usage: -n <number_of_passenger_threads> -c <number_of_car_threads> -p <capacity_per_car> -w <car_waiting_period> -r <car_ride_duration> -t <park open duration> -j<ride_queue_max_size>\n", exe_name);
}

void usage_error(char *opt)
{
    printf("ERROR: invalid argument for opt: %s\n", opt);
}


void monitor()
{
    while(current_time() <= t)
    {
        sleep(5);
        if(current_time() > t) break;
        pthread_mutex_lock(board_mutex);
        //printf("GOT BOARD\n");
        //pthread_mutex_lock(load_mutex);
        //printf("GOT LOAD\n");
        //pthread_mutex_lock(unload_mutex);
        //printf("GOT UNLOAD\n");
        pthread_mutex_lock(ticket_mutex);
        //printf("GOT TICKET\n");
        printf("\n[Monitor] SYSTEM STATE => \nTicket Queue: [");
        int i = 0;
        for (i = 0; i < ticket_queue->size; i++)
        {
            printf("Passenger %d, ", ticket_queue->ids[(ticket_queue->head + i) % ticket_queue->capacity]);
        }
        printf("]\nRide Queue: [");
        for (i = 0; i < board_queue->size; i++)
        {
            printf("Passenger %d, ", board_queue->ids[(board_queue->head + i) % board_queue->capacity]);
        }
        printf("]\n\n");
        pthread_mutex_unlock(board_mutex);
        //pthread_mutex_unlock(load_mutex);
        //pthread_mutex_unlock(unload_mutex);
        pthread_mutex_unlock(ticket_mutex);
    }
    //printf("EXITING\n");
    exit(0);
}



int main(int argc, char **argv)
{
    srand(time(NULL));
    int opt;
    char cl_opts[] = "n:c:p:w:r:t:j:h";
    while ((opt = getopt(argc, argv, cl_opts)) != -1)
    {
        switch (opt)
        {
            case 'n': n = atoi(optarg); if (n<0) {usage_error("n"); usage(argv[0]); exit(-1);} break;
            case 'c': c = atoi(optarg); if (c<0) {usage_error("c"); usage(argv[0]); exit(-1);} break;
            case 'p': p = atoi(optarg); if (p<0) {usage_error("p"); usage(argv[0]); exit(-1);} break;
            case 'w': w = atoi(optarg); if (w<0) {usage_error("w"); usage(argv[0]); exit(-1);} break;
            case 'r': r = atoi(optarg); if (r<0) {usage_error("r"); usage(argv[0]); exit(-1);} break;
            case 't': t = atoi(optarg); if (t<0) {usage_error("t"); usage(argv[0]); exit(-1);} break;
            case 'j': j = atoi(optarg); if (j<0) {usage_error("j"); usage(argv[0]); exit(-1);} break;
            case 'h': usage(argv[0]); break; 
        }
    }
    printf("- Number of passenger threads: %d\n", n);
    printf("- Number of cars: %d\n", c);
    printf("- Capacity per car: %d\n", p);
    printf("- Car waiting period: %d\n", w);
    printf("- Car ride durataion: %d\n", r);
    printf("- Park duration: %d seconds\n", t);
    printf("- Max ride queue size: %d\n\n", j);

    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
    ticket_mutex = mmap(NULL, sizeof(pthread_mutex_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    pthread_mutex_init(ticket_mutex, &attr);
    board_mutex = mmap(NULL, sizeof(pthread_mutex_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    pthread_mutex_init(board_mutex, &attr);
    load_mutex = mmap(NULL, sizeof(pthread_mutex_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    pthread_mutex_init(ticket_mutex, &attr);
    unload_mutex = mmap(NULL, sizeof(pthread_mutex_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    pthread_mutex_init(board_mutex, &attr);



    pthread_t *passenger_threads = malloc(n*sizeof(pthread_t));
    pthread_t *car_threads = malloc(c*sizeof(pthread_t));
    ticket_queue = init_queue(n);
    load_queue = init_queue(c);
    unload_queue = init_queue(c);
    board_queue = init_queue(j);

    loading_passengers = malloc(sizeof(int) * p);
    //space_left = p;
    



    start_time = time(NULL);
    int i;
    for (i = 0; i < c; i++)
    {
        pthread_create(&(car_threads[i]), NULL, car_thread, (void *) i);
    }
    for (i = 0; i < n; i++)
    {
        pthread_create(&(passenger_threads[i]), NULL, passenger_thread, (void *) i);
    }

    
    pid_t pid;
    pid = fork();
    if (pid == 0)
    {
        monitor();
    }
    wait(NULL);
    


    for (i = 0; i < c; i++)
    {
        pthread_join(car_threads[i], NULL);
    }
    for (i = 0; i < n; i++)
    {
        pthread_join(passenger_threads[i], NULL);
    }

    free_queue(ticket_queue);
    free_queue(load_queue);
    free_queue(unload_queue);
    free_queue(board_queue);
    free(loading_passengers);
    free(passenger_threads);
    free(car_threads);
    munmap(ticket_mutex, sizeof(pthread_mutex_t));
    munmap(load_mutex, sizeof(pthread_mutex_t));
    munmap(unload_mutex, sizeof(pthread_mutex_t));
    munmap(board_mutex, sizeof(pthread_mutex_t));

}