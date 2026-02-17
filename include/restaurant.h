#ifndef RESTAURANT_H
#define RESTAURANT_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <semaphore.h>
#include <time.h>
#include <errno.h>

// Configuration Constants
#define MAX_CUSTOMERS 20
#define QUEUE_SIZE 10
#define MENU_SIZE 5
#define SHM_NAME "/restaurant_shm"
#define MAX_DISH_NAME 50

// Scheduling Algorithms
typedef enum {
    SCHED_FCFS,
    SCHED_SJF,
    SCHED_PRIORITY
} SchedulingAlg;

// Order Structure
typedef struct {
    int customer_id;
    int dish_id;
    int preparation_time;
    int priority;
    time_t arrival_time;
    time_t start_prep_time;
    time_t completion_time;
    int is_active;
} Order;

// Menu Item Structure
typedef struct {
    char name[MAX_DISH_NAME];
    int preparation_time;
    int priority;  // Complexity priority (1-5, 1=highest priority)
} MenuItem;

// Statistics Structure
typedef struct {
    int total_customers;
    int customers_served;
    int total_wait_time;
    int total_turnaround_time;
    int max_wait_time;
    int min_wait_time;
    int orders_completed;
    int orders_rejected;
} Statistics;

// Shared Memory Structure
typedef struct {
    // Menu
    MenuItem menu[MENU_SIZE];
    
    // Order Queue (Circular Buffer)
    Order order_queue[QUEUE_SIZE];
    int front;
    int rear;
    int count;
    
    // Synchronization Primitives
    sem_t mutex;           // Protects queue access
    sem_t empty_slots;     // Counts empty slots
    sem_t filled_slots;    // Counts filled slots
    sem_t stats_mutex;     // Protects statistics
    
    // Customer Semaphores (for signaling)
    sem_t customer_sem[MAX_CUSTOMERS];
    
    // Scheduling
    SchedulingAlg current_algorithm;
    
    // Statistics
    Statistics stats;
    
    // Restaurant State
    int kitchen_running;
    int total_seats;
    int available_seats;
    sem_t seats_mutex;
    sem_t seats_available;
    
    // Logging
    char log_buffer[1024];
    sem_t log_mutex;
} RestaurantData;

// Function Prototypes
void initialize_menu(RestaurantData *data);
void initialize_shared_memory(RestaurantData **data);
void cleanup_shared_memory(RestaurantData *data);
void print_menu(RestaurantData *data);
void log_message(RestaurantData *data, const char *format, ...);
void print_statistics(RestaurantData *data);

// Scheduling Functions
Order select_order_fcfs(RestaurantData *data);
Order select_order_sjf(RestaurantData *data);
Order select_order_priority(RestaurantData *data);
void remove_order_from_queue(RestaurantData *data, int index);

// Kitchen Process
void run_kitchen(RestaurantData *data);

// Customer Process
void run_customer(RestaurantData *data, int customer_id);

#endif // RESTAURANT_H