#include "../include/restaurant.h"

void run_customer(RestaurantData *data, int customer_id) {
    // Simulate arrival time (0-3 seconds)
    int arrival_delay = rand() % 4;
    log_message(data, "[CUSTOMER %d] Arriving at restaurant (delay: %d sec)", 
                customer_id, arrival_delay);
    sleep(arrival_delay);
    
    // Try to get a seat
    if (sem_trywait(&data->seats_available) != 0) {
        log_message(data, "[CUSTOMER %d] No seats available! Leaving...", customer_id);
        sem_wait(&data->stats_mutex);
        data->stats.orders_rejected++;
        sem_post(&data->stats_mutex);
        return;
    }
    
    log_message(data, "[CUSTOMER %d] Got a seat! (Available seats: %d)", 
                customer_id, data->available_seats - 1);
    
    // Select random dish
    int dish_id = rand() % MENU_SIZE;
    
    // Wait for empty slot in order queue
    if (sem_trywait(&data->empty_slots) != 0) {
        log_message(data, "[CUSTOMER %d] Restaurant too busy! Leaving...", customer_id);
        sem_post(&data->seats_available); // Release seat
        sem_wait(&data->stats_mutex);
        data->stats.orders_rejected++;
        sem_post(&data->stats_mutex);
        return;
    }
    
    // Create order
    Order order;
    order.customer_id = customer_id;
    order.dish_id = dish_id;
    order.preparation_time = data->menu[dish_id].preparation_time;
    order.priority = data->menu[dish_id].priority;
    order.arrival_time = time(NULL);
    order.is_active = 1;
    
    // Add order to queue
    sem_wait(&data->mutex);
    
    data->order_queue[data->rear] = order;
    data->rear = (data->rear + 1) % QUEUE_SIZE;
    data->count++;
    
    log_message(data, "[CUSTOMER %d] Placed order: %s", 
                customer_id, data->menu[dish_id].name);
    
    sem_post(&data->mutex);
    
    // Signal kitchen that order is ready
    sem_post(&data->filled_slots);
    
    // Wait for order to be ready
    log_message(data, "[CUSTOMER %d] Waiting for food...", customer_id);
    sem_wait(&data->customer_sem[customer_id - 1]);
    
    // Simulate eating
    int eat_time = 2 + (rand() % 3); // 2-4 seconds
    log_message(data, "[CUSTOMER %d] Food received! Eating for %d sec...", 
                customer_id, eat_time);
    sleep(eat_time);
    
    // Leave restaurant
    sem_post(&data->seats_available);
    log_message(data, "[CUSTOMER %d] Finished meal and left. Goodbye!", customer_id);
}