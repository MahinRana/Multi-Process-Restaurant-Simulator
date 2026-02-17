#include "../include/restaurant.h"

// This file contains the advanced scheduling logic implementations
// The main scheduling functions are already in kitchen.c
// This file serves as a placeholder for more complex scheduling algorithms

// Function to analyze scheduling performance
void compare_scheduling_algorithms(RestaurantData *data) {
    printf("\n=== SCHEDULING ALGORITHM COMPARISON ===\n");
    printf("Current Algorithm: ");
    switch(data->current_algorithm) {
        case SCHED_FCFS:
            printf("First Come First Serve\n");
            printf("Characteristics: Fair, simple, but may lead to convoy effect\n");
            break;
        case SCHED_SJF:
            printf("Shortest Job First\n");
            printf("Characteristics: Minimizes average wait time, but may cause starvation\n");
            break;
        case SCHED_PRIORITY:
            printf("Priority Based\n");
            printf("Characteristics: Important orders processed first, may cause starvation\n");
            break;
    }
    printf("=====================================\n");
}

// Function to detect starvation (for advanced implementation)
void check_for_starvation(RestaurantData *data) {
    sem_wait(&data->mutex);
    
    time_t current_time = time(NULL);
    int index = data->front;
    
    for (int i = 0; i < data->count; i++) {
        if (data->order_queue[index].is_active) {
            int wait_time = current_time - data->order_queue[index].arrival_time;
            if (wait_time > 10) { // Starvation threshold
                printf("[WARNING] Customer %d has been waiting for %d seconds!\n", 
                       data->order_queue[index].customer_id, wait_time);
                
                // Boost priority to prevent starvation (aging)
                if (data->current_algorithm == SCHED_PRIORITY) {
                    data->order_queue[index].priority = 1; // Highest priority
                }
            }
        }
        index = (index + 1) % QUEUE_SIZE;
    }
    
    sem_post(&data->mutex);
}