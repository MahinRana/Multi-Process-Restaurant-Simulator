#include "../include/restaurant.h"
#include <stdarg.h>

void initialize_menu(RestaurantData *data) {
    // Initialize menu with dishes, preparation times, and priorities
    strcpy(data->menu[0].name, "Margherita Pizza");
    data->menu[0].preparation_time = 3;
    data->menu[0].priority = 3;
    
    strcpy(data->menu[1].name, "Pasta Carbonara");
    data->menu[1].preparation_time = 4;
    data->menu[1].priority = 2;
    
    strcpy(data->menu[2].name, "Caesar Salad");
    data->menu[2].preparation_time = 2;
    data->menu[2].priority = 5;
    
    strcpy(data->menu[3].name, "Grilled Salmon");
    data->menu[3].preparation_time = 5;
    data->menu[3].priority = 1;
    
    strcpy(data->menu[4].name, "Chocolate Cake");
    data->menu[4].preparation_time = 1;
    data->menu[4].priority = 4;
}

void initialize_shared_memory(RestaurantData **data) {
    // Create shared memory object
    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd == -1) {
        perror("shm_open failed");
        exit(1);
    }
    
    // Configure size
    if (ftruncate(shm_fd, sizeof(RestaurantData)) == -1) {
        perror("ftruncate failed");
        exit(1);
    }
    
    // Map shared memory
    *data = (RestaurantData *)mmap(0, sizeof(RestaurantData), 
                                   PROT_READ | PROT_WRITE, 
                                   MAP_SHARED, shm_fd, 0);
    if (*data == MAP_FAILED) {
        perror("mmap failed");
        exit(1);
    }
    
    close(shm_fd);
}

void cleanup_shared_memory(RestaurantData *data) {
    munmap(data, sizeof(RestaurantData));
    shm_unlink(SHM_NAME);
}

void initialize_semaphores(RestaurantData *data) {
    // Initialize semaphores
    sem_init(&data->mutex, 1, 1);
    sem_init(&data->empty_slots, 1, QUEUE_SIZE);
    sem_init(&data->filled_slots, 1, 0);
    sem_init(&data->stats_mutex, 1, 1);
    sem_init(&data->log_mutex, 1, 1);
    sem_init(&data->seats_mutex, 1, 1);
    
    // Initialize customer semaphores
    for (int i = 0; i < MAX_CUSTOMERS; i++) {
        sem_init(&data->customer_sem[i], 1, 0);
    }
    
    // Initialize statistics
    data->stats.total_customers = 0;
    data->stats.customers_served = 0;
    data->stats.total_wait_time = 0;
    data->stats.total_turnaround_time = 0;
    data->stats.max_wait_time = 0;
    data->stats.min_wait_time = 999999;
    data->stats.orders_completed = 0;
    data->stats.orders_rejected = 0;
    
    // Initialize queue
    data->front = 0;
    data->rear = 0;
    data->count = 0;
    
    // Initialize restaurant state
    data->kitchen_running = 1;
    data->total_seats = 10;
    data->available_seats = 10;
    sem_init(&data->seats_available, 1, data->total_seats);
    
    // Set default scheduling algorithm
    data->current_algorithm = SCHED_FCFS;
}

void print_menu(RestaurantData *data) {
    printf("\n=== MENU ===\n");
    for (int i = 0; i < MENU_SIZE; i++) {
        printf("%d. %s (Prep Time: %d sec, Priority: %d)\n", 
               i + 1, 
               data->menu[i].name,
               data->menu[i].preparation_time,
               data->menu[i].priority);
    }
    printf("============\n\n");
}

void log_message(RestaurantData *data, const char *format, ...) {
    sem_wait(&data->log_mutex);
    
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
    fflush(stdout);
    
    sem_post(&data->log_mutex);
}

void print_statistics(RestaurantData *data) {
    printf("\n=== FINAL STATISTICS ===\n");
    printf("Total Customers: %d\n", data->stats.total_customers);
    printf("Customers Served: %d\n", data->stats.customers_served);
    printf("Orders Rejected: %d\n", data->stats.orders_rejected);
    
    if (data->stats.customers_served > 0) {
        printf("Average Wait Time: %.2f seconds\n", 
               (float)data->stats.total_wait_time / data->stats.customers_served);
        printf("Average Turnaround Time: %.2f seconds\n", 
               (float)data->stats.total_turnaround_time / data->stats.customers_served);
        printf("Max Wait Time: %d seconds\n", data->stats.max_wait_time);
        printf("Min Wait Time: %d seconds\n", data->stats.min_wait_time);
    }
    printf("=======================\n");
}

int main(int argc, char *argv[]) {
    RestaurantData *data;
    pid_t kitchen_pid;
    pid_t customer_pids[MAX_CUSTOMERS];
    int num_customers;
    int algorithm_choice;
    
    // Seed random number generator
    srand(time(NULL));
    
    // Get user input
    printf("=== Multi-process Restaurant Simulator ===\n");
    printf("Enter number of customers (1-%d): ", MAX_CUSTOMERS);
    scanf("%d", &num_customers);
    
    if (num_customers < 1 || num_customers > MAX_CUSTOMERS) {
        printf("Invalid number of customers. Using default: 5\n");
        num_customers = 5;
    }
    
    printf("Select Scheduling Algorithm:\n");
    printf("1. First Come First Serve (FCFS)\n");
    printf("2. Shortest Job First (SJF)\n");
    printf("3. Priority Based\n");
    printf("Choice: ");
    scanf("%d", &algorithm_choice);
    
    // Initialize shared memory
    initialize_shared_memory(&data);
    initialize_semaphores(data);
    initialize_menu(data);
    
    // Set scheduling algorithm
    switch(algorithm_choice) {
        case 1: data->current_algorithm = SCHED_FCFS; break;
        case 2: data->current_algorithm = SCHED_SJF; break;
        case 3: data->current_algorithm = SCHED_PRIORITY; break;
        default: data->current_algorithm = SCHED_FCFS;
    }
    
    printf("\nRestaurant opened with %d seats!\n", data->total_seats);
    print_menu(data);
    
    // Create kitchen process
    kitchen_pid = fork();
    if (kitchen_pid == 0) {
        // Child process - Kitchen
        run_kitchen(data);
        exit(0);
    } else if (kitchen_pid < 0) {
        perror("Fork failed for kitchen");
        exit(1);
    }
    
    // Give kitchen time to initialize
    sleep(1);
    
    // Create customer processes
    data->stats.total_customers = num_customers;
    
    for (int i = 0; i < num_customers; i++) {
        customer_pids[i] = fork();
        if (customer_pids[i] == 0) {
            // Child process - Customer
            run_customer(data, i + 1);
            exit(0);
        } else if (customer_pids[i] < 0) {
            perror("Fork failed for customer");
        }
        
        // Stagger customer arrivals
        usleep(rand() % 500000); // 0-500ms delay between customer creations
    }
    
    // Wait for all customers to finish
    for (int i = 0; i < num_customers; i++) {
        waitpid(customer_pids[i], NULL, 0);
    }
    
    // Signal kitchen to shut down
    data->kitchen_running = 0;
    sem_post(&data->filled_slots); // Wake up kitchen if waiting
    
    // Wait for kitchen to finish
    waitpid(kitchen_pid, NULL, 0);
    
    // Print final statistics
    print_statistics(data);
    
    // Cleanup
    cleanup_shared_memory(data);
    
    return 0;
}