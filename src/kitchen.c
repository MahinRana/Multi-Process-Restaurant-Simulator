#include "../include/restaurant.h"

Order select_order_fcfs(RestaurantData *data) {
    return data->order_queue[data->front];
}

Order select_order_sjf(RestaurantData *data) {
    int shortest_index = data->front;
    int shortest_time = data->order_queue[data->front].preparation_time;
    
    int index = data->front;
    for (int i = 0; i < data->count; i++) {
        if (data->order_queue[index].is_active && 
            data->order_queue[index].preparation_time < shortest_time) {
            shortest_time = data->order_queue[index].preparation_time;
            shortest_index = index;
        }
        index = (index + 1) % QUEUE_SIZE;
    }
    
    return data->order_queue[shortest_index];
}

Order select_order_priority(RestaurantData *data) {
    int highest_priority_index = data->front;
    int highest_priority = data->order_queue[data->front].priority;
    
    int index = data->front;
    for (int i = 0; i < data->count; i++) {
        if (data->order_queue[index].is_active && 
            data->order_queue[index].priority < highest_priority) { // Lower number = higher priority
            highest_priority = data->order_queue[index].priority;
            highest_priority_index = index;
        }
        index = (index + 1) % QUEUE_SIZE;
    }
    
    return data->order_queue[highest_priority_index];
}

void remove_order_from_queue(RestaurantData *data, int index) {
    // Mark as inactive instead of physically removing
    data->order_queue[index].is_active = 0;
    
    // If it's the front, advance front until we find an active order
    if (index == data->front) {
        while (data->count > 0 && !data->order_queue[data->front].is_active) {
            data->front = (data->front + 1) % QUEUE_SIZE;
            data->count--;
        }
    } else {
        data->count--;
    }
}

void run_kitchen(RestaurantData *data) {
    log_message(data, "[KITCHEN] Kitchen opened for business!");
    
    while (data->kitchen_running || data->count > 0) {
        // Wait for an order
        if (sem_wait(&data->filled_slots) != 0) {
            if (errno == EINTR) continue;
            break;
        }
        
        // Check if we should shut down
        if (!data->kitchen_running && data->count == 0) {
            sem_post(&data->filled_slots); // Restore for other potential waiters
            break;
        }
        
        // Lock queue for order selection
        sem_wait(&data->mutex);
        
        Order current_order;
        int selected_index;
        
        // Select order based on scheduling algorithm
        switch(data->current_algorithm) {
            case SCHED_FCFS:
                current_order = select_order_fcfs(data);
                selected_index = data->front;
                break;
            case SCHED_SJF:
                current_order = select_order_sjf(data);
                // Find the index of this order
                for (int i = 0; i < QUEUE_SIZE; i++) {
                    if (data->order_queue[i].customer_id == current_order.customer_id &&
                        data->order_queue[i].is_active) {
                        selected_index = i;
                        break;
                    }
                }
                break;
            case SCHED_PRIORITY:
                current_order = select_order_priority(data);
                // Find the index of this order
                for (int i = 0; i < QUEUE_SIZE; i++) {
                    if (data->order_queue[i].customer_id == current_order.customer_id &&
                        data->order_queue[i].is_active) {
                        selected_index = i;
                        break;
                    }
                }
                break;
            default:
                current_order = select_order_fcfs(data);
                selected_index = data->front;
        }
        
        // Record start preparation time
        current_order.start_prep_time = time(NULL);
        
        log_message(data, "[KITCHEN] Preparing order for Customer %d (Dish: %s, Prep Time: %d sec)", 
                   current_order.customer_id,
                   data->menu[current_order.dish_id].name,
                   current_order.preparation_time);
        
        // Remove order from queue
        remove_order_from_queue(data, selected_index);
        
        // Unlock queue
        sem_post(&data->mutex);
        
        // Simulate food preparation
        sleep(current_order.preparation_time);
        
        // Record completion time
        current_order.completion_time = time(NULL);
        
        // Calculate wait time
        int wait_time = current_order.completion_time - current_order.arrival_time;
        int turnaround_time = current_order.completion_time - current_order.arrival_time;
        
        // Update statistics
        sem_wait(&data->stats_mutex);
        data->stats.customers_served++;
        data->stats.total_wait_time += wait_time;
        data->stats.total_turnaround_time += turnaround_time;
        data->stats.orders_completed++;
        
        if (wait_time > data->stats.max_wait_time) {
            data->stats.max_wait_time = wait_time;
        }
        if (wait_time < data->stats.min_wait_time) {
            data->stats.min_wait_time = wait_time;
        }
        sem_post(&data->stats_mutex);
        
        // Signal customer that order is ready
        log_message(data, "[KITCHEN] Order ready for Customer %d (Wait time: %d sec)", 
                   current_order.customer_id, wait_time);
        sem_post(&data->customer_sem[current_order.customer_id - 1]);
        
        // Signal that an empty slot is now available
        sem_post(&data->empty_slots);
    }
    
    log_message(data, "[KITCHEN] Kitchen closed for the day!");
}