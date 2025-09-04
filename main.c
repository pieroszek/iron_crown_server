/* SERVER SIDE */


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <errno.h>

// ==================== CONSTANTS ====================
#define PORT 8080
#define BUFFER_SIZE 1024
#define MAX_CLIENTS 10
#define MAX_CITIES 100
#define MAX_ARMIES 100
#define MAX_LORIES 100
#define TICK_RATE 1000 // 1000ms

// ==================== DATA STRUCTURES ====================
typedef struct { 
	int x;
        int y;
        int p;
        int o;
        int rt;
        int r;
} city_t;

typedef struct {
	int x;
	int y;
	int s;
	int o;
	int tx;
	int ty;
	int m; // should be moving flag. 0 is stationed, 1 is moving
	
} army_t;

typedef struct {
	int x;
	int y;
	int o;
	int rt;
	int r;
} lory_t;


typedef struct {
        int client_sockets[MAX_CLIENTS];
        pthread_mutex_t clients_mutex;

        city_t cities[MAX_CITIES];
        int city_count;
        pthread_mutex_t cities_mutex;
	
	army_t armies[MAX_ARMIES];
	int army_count;
	pthread_mutex_t armies_mutex;

	lory_t lories[MAX_LORIES];
	int lory_count;
	pthread_mutex_t lories_mutex;
} server_state_t;

typedef struct {
        int socket;
        server_state_t* state;
} client_thread_arg_t;

// ==================== SERVER STATE MANAGEMENT ====================
void server_state_init(server_state_t* state) {
        memset(state->client_sockets, 0, sizeof(state->client_sockets));
        pthread_mutex_init(&state->clients_mutex, NULL);
        pthread_mutex_init(&state->cities_mutex, NULL);
        state->city_count = 0;

	pthread_mutex_init(&state->armies_mutex, NULL);
	state->army_count = 0;

	pthread_mutex_init(&state->lories_mutex, NULL);
	state->lory_count = 0;
}

void server_state_cleanup(server_state_t* state) {
        pthread_mutex_destroy(&state->clients_mutex);
        pthread_mutex_destroy(&state->cities_mutex);
	pthread_mutex_destroy(&state->armies_mutex);
}

void add_city(server_state_t* state, int x, int y, int p, int o, int rt, int r) {
        pthread_mutex_lock(&state->cities_mutex);
        if (state->city_count < MAX_CITIES) {
                state->cities[state->city_count].x = x;
                state->cities[state->city_count].y = y;
                state->cities[state->city_count].p = p;
                state->cities[state->city_count].o = o;
                state->cities[state->city_count].rt = rt;
                state->cities[state->city_count].r = r;
                state->city_count++;
        }
        pthread_mutex_unlock(&state->cities_mutex);
}

void add_army(server_state_t* state, int x, int y, int s, int o) {
	pthread_mutex_lock(&state->armies_mutex);
	if (state->army_count < MAX_ARMIES) {
		state->armies[state->army_count].x = x;
		state->armies[state->army_count].y = y;
		state->armies[state->army_count].o = o;
		state->armies[state->army_count].s = s;

		state->armies[state->army_count].m = 0;
		state->armies[state->army_count].tx = -1;
		state->armies[state->army_count].ty = -1;
		state->army_count++;
	}
	pthread_mutex_unlock(&state->armies_mutex);
}

void add_lory(server_state_t* state, int x, int y, int rt, int r, int o) {
	pthread_mutex_lock(&state->lories_mutex);
	if (state->lory_count < MAX_LORIES) {
		state->lories[state->lory_count].x = x;
		state->lories[state->lory_count].y = y;
		state->lories[state->lory_count].r = r;
		state->lories[state->lory_count].rt = rt;
		state->lories[state->lory_count].o = o;
		state->lory_count++;
	}
	pthread_mutex_unlock(&state->lories_mutex);
}

void init_game_structures(server_state_t* state) {
        // Add some test cities
        add_city(state, 5, 5, 100, 1, 1, 10);
	usleep(100);
        add_city(state, 10, 10, 80, 2, 2, 8);
	
	usleep(100);
        add_city(state, 15, 15, 120, 1, 1, 12);
		usleep(100);
	add_city(state, 1, 5, 100, 1, 1, 10);
	usleep(100);
        add_city(state, 2, 10, 80, 2, 2, 8);
		usleep(100);
        add_city(state, 3, 15, 120, 1, 1, 12);
	usleep(100);
	add_army(state, 1, 1, 1, 1);
	usleep(100);
	add_lory(state, 3, 3, 1, 1, 1);

	

}

// ==================== NETWORK FUNCTIONS ====================
void broadcast_message(server_state_t* state, const char* message, int sender_socket) {
        pthread_mutex_lock(&state->clients_mutex);
        
        for (int i = 0; i < MAX_CLIENTS; i++) {
                if (state->client_sockets[i] != 0 && state->client_sockets[i] != sender_socket) {
                        if (send(state->client_sockets[i], message, strlen(message), 0) < 0) {
                                perror("send failed");
                                close(state->client_sockets[i]);
                                state->client_sockets[i] = 0;
                        }
                }
        }
        
        pthread_mutex_unlock(&state->clients_mutex);
}

void send_game_state(server_state_t* state, int socket) {
        char buffer[BUFFER_SIZE];
        int len;
        
        // Send cities
        pthread_mutex_lock(&state->cities_mutex);
        for (int i = 0; i < state->city_count; i++) {
                len = snprintf(buffer, BUFFER_SIZE, "CITY %d %d %d %d %d %d\n",
                              state->cities[i].x, state->cities[i].y, 
                              state->cities[i].p, state->cities[i].o,
                              state->cities[i].rt, state->cities[i].r);
                send(socket, buffer, len, 0);
		usleep(1000);
        }
        pthread_mutex_unlock(&state->cities_mutex);
        
	// Send Armies
        pthread_mutex_lock(&state->armies_mutex);
        for (int i = 0; i < state->army_count; i++) {
                len = snprintf(buffer, BUFFER_SIZE, "ARMY %d %d %d %d\n",
                              state->armies[i].x, state->armies[i].y,     
                              state->armies[i].s, state->armies[i].o);
                send(socket, buffer, len, 0);
		usleep(1000);
        }
        pthread_mutex_unlock(&state->armies_mutex);

	// Send Lories
	pthread_mutex_lock(&state->lories_mutex);
	for (int i = 0; i < state->lory_count; i++) {
		len = snprintf(buffer, BUFFER_SIZE, "LORY %d %d %d %d %d\n",
				state->lories[i].x, 
				state->lories[i].y,
				state->lories[i].rt,
				state->lories[i].r,
				state->lories[i].o);
		send(socket, buffer, len, 0);
		usleep(1000);
	}
	pthread_mutex_unlock(&state->lories_mutex);

        // Send end marker
        send(socket, "END_INIT\n", 9, 0);
}

void send_army_state ( server_state_t* state, int socket) { 
	char buffer[BUFFER_SIZE];
        int len;
	
	pthread_mutex_lock(&state->armies_mutex);
        for (int i = 0; i < state->army_count; i++) {
                len = snprintf(buffer, BUFFER_SIZE, "ARMY %d %d %d %d\n",
                              state->armies[i].x, state->armies[i].y,     
                              state->armies[i].s, state->armies[i].o);
                send(socket, buffer, len, 0);
		usleep(1000);
        }
        pthread_mutex_unlock(&state->armies_mutex);

	send(socket, "END_INIT\n", 9, 0);


}

int add_client(server_state_t* state, int socket) {
        pthread_mutex_lock(&state->clients_mutex);
        int added = 0;
        
        for (int i = 0; i < MAX_CLIENTS; i++) {
                if (state->client_sockets[i] == 0) {
                        state->client_sockets[i] = socket;
                        added = 1;
                        break;
                }
        }
        
        pthread_mutex_unlock(&state->clients_mutex);
        return added;
}

void remove_client(server_state_t* state, int socket) {
        pthread_mutex_lock(&state->clients_mutex);
        
        for (int i = 0; i < MAX_CLIENTS; i++) {
                if (state->client_sockets[i] == socket) {
                        state->client_sockets[i] = 0;
                        break;
                }
        }
        
        pthread_mutex_unlock(&state->clients_mutex);
}

// ==================== GAME LOGIC ========================

int check_for_lory (server_state_t* state, int x, int y) {

	for (int i = 0; i < state->lory_count; i++) {
		if (x == state->lories[i].x && y == state->lories[i].y){
			return 1;
		}
	}
	return 0;
}

int check_for_army (server_state_t* state, int x, int y) {

	for (int i = 0; i < state->army_count; i++) {
		if (x == state->armies[i].x && y == state->armies[i].y){
			return 1;
		}
	}
	return 0;
}


int check_for_city (server_state_t* state, int x, int y){
	// no thread lock since this is only to check 
	for (int i = 0; i < state->city_count; i++) {
		if (x == state->cities[i].x && y == state->cities[i].y) {
			return 1;
		}
	}
	
	return 0;
}

int check_for_owner (server_state_t* state, char c, int x, int y, int o) {
	
	if ( c == 'A' ) {
		for (int i = 0; i < state->army_count; i++) {
			if (state->armies[i].o == o) {
				return 1;
			}
		}
	}
	return 0;
}

int move_army (server_state_t* state, int x, int y, int tx, int ty) {
	
	for (int i = 0; i < state->army_count; i++) {
		if (x == state->armies[i].x && y == state->armies[i].y) {
			state->armies[i].m = 1;
			state->armies[i].tx = tx;
			state->armies[i].ty = ty;

			return 1;
		}
	}
	return 0;
}

int update_armies (server_state_t* state){
	for( int i = 0; i < state->army_count; i++) {
		if ( state->armies[i].m > 0 ) {
			if ( state->armies[i].tx > state->armies[i].x ) {
				state->armies[i].x++;
			}

			else if ( state->armies[i].tx < state->armies[i].x ) {
				state->armies[i].x--;
			}
		}
	}
	return 0;
}
	

// ==================== CLIENT HANDLER ====================
void* client_handler(void* arg) {
        client_thread_arg_t* client_arg = (client_thread_arg_t*)arg;
        int socket = client_arg->socket;
        server_state_t* state = client_arg->state;
        free(client_arg); // Free the argument structure
        
        char buffer[BUFFER_SIZE];
        int read_size;
        
        printf("Client connected: %d\n", socket);
        
        // Send initial game state
	sleep(2); //wait for init_structure function to finish
	send_game_state(state, socket);

	
        
        while ((read_size = recv(socket, buffer, BUFFER_SIZE, 0))) {
                if (read_size <= 0) break;
		
		
		
	
	
                
                buffer[read_size] = '\0';
                printf("Received from %d: %s\n", socket, buffer);
                
                // Handle click messages
                int x, y;
		int tx, ty; //target x and y
		if (sscanf(buffer, "AMOV %d %d %d %d", &x, &y, &tx, &ty) == 4){
			//logic for now moving the army from x,y to tx,ty on serverside while updating ALL clients
			printf("amov test x%d y%d tx%d ty%d\n", x,y,tx,ty); //works
			move_army(state, x, y, tx, ty);
		}
                if (sscanf(buffer, "CLICK %d %d", &x, &y) == 2) {
                        printf("Client %d clicked at (%d,%d)\n", socket, x, y);
			
		
		

			if (check_for_city(state, x,y)) {
				add_army(state, x+1, y, 1, 0);
				char army_r[BUFFER_SIZE];
				snprintf(army_r, sizeof(army_r), "ARMY %d %d %d %d\n", x + 1, y, 1, 0);
				// Broadcast to all clients (including sender)
				pthread_mutex_lock(&state->clients_mutex);
				for (int i = 0; i < MAX_CLIENTS; i++) {
					if (state->client_sockets[i] != 0) {
						send(state->client_sockets[i], army_r, strlen(army_r), 0);
					}
				}
				pthread_mutex_unlock(&state->clients_mutex);

			}

			if (check_for_army(state, x, y)) {
				int o = 1; // 0 is for testing, no player can have it
					   // 1 is for tesdting, no player can have it
				if (check_for_owner(state, 'A', x, y, o)) {
					//so the player does own the army
					


				}
				else {
					//the player doesnt own the army 
				}
			}
                        
			else {
				// Create response message
				char response[BUFFER_SIZE];
				snprintf(response, sizeof(response), "SET %d %d\n", x, y);
				
				// Broadcast to all clients (including sender)
				pthread_mutex_lock(&state->clients_mutex);
				for (int i = 0; i < MAX_CLIENTS; i++) {
					if (state->client_sockets[i] != 0) {
						send(state->client_sockets[i], response, strlen(response), 0);
					}
				}
				pthread_mutex_unlock(&state->clients_mutex);
			}
                }
                
                memset(buffer, 0, BUFFER_SIZE);
        }
        
        printf("Client disconnected: %d\n", socket);
        remove_client(state, socket);
        close(socket);
        
        return NULL;
}

// ==================== SERVER INITIALIZATION ====================
int create_server_socket() {
        int server_fd;
        int opt = 1;
        
        // Create socket
        if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
                perror("socket failed");
                return -1;
        }
        
        // Set socket options
        if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
                perror("setsockopt");
                close(server_fd);
                return -1;
        }
        
        return server_fd;
}

int bind_server_socket(int server_fd) {
        struct sockaddr_in address;
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(PORT);
        
        // Bind socket
        if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
                perror("bind failed");
                return -1;
        }
        
        return 0;
}

int start_listening(int server_fd) {
        // Listen
        if (listen(server_fd, 3) < 0) {
                perror("listen");
                return -1;
        }
        
        return 0;
}

// ==================== MAIN SERVER LOOP ====================
void run_server_loop(int server_fd, server_state_t* state) {
        struct sockaddr_in address;
        int addrlen = sizeof(address);
        
        printf("Server listening on port %d...\n", PORT);
        
        while (1) {
                int new_socket;
                pthread_t thread_id;

		update_armies(state); //
                
                // Accept new connection
                if ((new_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen)) < 0) {
                        perror("accept");
                        continue;
                }
                
                printf("New connection from %s:%d\n", 
                       inet_ntoa(address.sin_addr), ntohs(address.sin_port));
                
                // Add new client to array
                if (!add_client(state, new_socket)) {
                        printf("Max clients reached, rejecting connection\n");
                        close(new_socket);
                        continue;
                }
                
                // Create thread for new client
                client_thread_arg_t* client_arg = malloc(sizeof(client_thread_arg_t));
                client_arg->socket = new_socket;
                client_arg->state = state;
                
                if (pthread_create(&thread_id, NULL, client_handler, (void*)client_arg) < 0) {
                        perror("could not create thread");
                        remove_client(state, new_socket);
                        close(new_socket);
                        free(client_arg);
                        continue;
                }
                
                // Detach thread so resources are freed automatically
                pthread_detach(thread_id);
        }
}

// ==================== MAIN APPLICATION ====================
int main() {
        int server_fd;
        server_state_t state;
        
        // Initialize server state
        server_state_init(&state);
        
        // Initialize game structures
        init_game_structures(&state);
        
        // Create server socket
        server_fd = create_server_socket();
        if (server_fd < 0) {
                exit(EXIT_FAILURE);
        }
        
        // Bind and listen
        if (bind_server_socket(server_fd) < 0 || start_listening(server_fd) < 0) {
                close(server_fd);
                exit(EXIT_FAILURE);
        }
        
        // Run the main server loop
        run_server_loop(server_fd, &state);
        
        // Cleanup (this code is typically never reached)
        close(server_fd);
        server_state_cleanup(&state);
        
        return 0;
}
