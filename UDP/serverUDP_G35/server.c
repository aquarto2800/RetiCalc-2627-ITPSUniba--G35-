#define _CRT_SECURE_NO_WARNINGS

#if defined WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
typedef int socklen_t;
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#define closesocket close
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define DEFAULT_PORT 27015
#define BUFFER_SIZE 512
#define MAX_CLIENTS 64

typedef struct {
    unsigned long ip;
    unsigned short port;
} Client;

static Client known_clients[MAX_CLIENTS];
static int num_known_clients = 0;
static int next_client_index = 0;

void clearwinsock() {
    #if defined WIN32
        WSACleanup();
    #endif
}

void errorhandler(const char *message) {
    fprintf(stderr, "Error: %s\n", message);
}

/* se il client ha già inviato un messaggio */
int is_known_client(const struct sockaddr_in *a) {
    for (int i = 0; i < num_known_clients; i++) {
        if (known_clients[i].ip == a->sin_addr.s_addr && known_clients[i].port == a->sin_port) {
            return 1;
        }
    }
    return 0;
}

/* aggiunge un client e se la lista è piena sostituisce il client più vecchio */
void add_known_client(const struct sockaddr_in *a) {
    known_clients[next_client_index].ip = a->sin_addr.s_addr;
    known_clients[next_client_index].port = a->sin_port;
    next_client_index = (next_client_index + 1) % MAX_CLIENTS;
    if (num_known_clients < MAX_CLIENTS) num_known_clients++;
}

/*converte in maiuscolo ogni vocale della stringa*/
void uppercase_vowels(char *str) {
    for (; *str; str++) {
        switch (*str) {
            case 'a': case 'e': case 'i': case 'o': case 'u':
                *str = (char)toupper((unsigned char)*str);
        }
    }
}

int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;
    if(argc > 1) port = atoi(argv[1]);
    if(port < 1 || port > 65535) {
        errorhandler("Numero di porta non valido. Deve essere compreso tra 1 e 65535.");
        return -1;
    }

    #if defined WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            errorhandler("Errore inizializzazione Winsock.");
            return -1;
        }
    #endif

    //Creazione socket UDP
    int sock=socket(PF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if(sock < 0) {
        errorhandler("Errore creazione socket.");
        clearwinsock();
        return -1;
    }

    struct sockaddr_in sad;
    memset(&sad, 0, sizeof(sad));
    sad.sin_family = AF_INET;
    sad.sin_addr.s_addr=htonl(INADDR_ANY);
    sad.sin_port=htons((unsigned short)port);

    if(bind(sock, (struct sockaddr*)&sad, sizeof(sad)) <0) {
        errorhandler("Errore bind socket.");
        closesocket(sock);
        clearwinsock();
        return -1;
    }

    printf("Server UDP in attesa sulla porta %d...\n", port);

    // Il server resta sempre in attesa di pacchetti
    while (1) {
        char buf[BUFFER_SIZE];
        struct sockaddr_in cad;
        socklen_t cad_len = sizeof(cad);

        int n = recvfrom(sock, buf, BUFFER_SIZE - 1, 0, (struct sockaddr *)&cad, &cad_len);
        if (n <= 0) continue;   // errore o datagramma vuoto: ignoro
        buf[n] = '\0';

        if (!is_known_client(&cad)) {
            // Messaggio iniziale di un nuovo client
            add_known_client(&cad);

            struct hostent *host = gethostbyaddr((char *)&cad.sin_addr, 4, AF_INET);
            const char *name = host ? host->h_name : inet_ntoa(cad.sin_addr);
            printf("MSG ricevuto dal client con nomehost: %s (messaggio: \"%s\")\n", name, buf);

            if (sendto(sock, "OK", 2, 0, (struct sockaddr *)&cad, cad_len) != 2)
                errorhandler("sendto() ha inviato un numero di byte diverso dall'atteso");
        } else {
            // Stringa da manipolare
            uppercase_vowels(buf);
            printf("Stringa elaborata: %s\n", buf);

            if (sendto(sock, buf, n, 0, (struct sockaddr *)&cad, cad_len) != n)
                errorhandler("sendto() ha inviato un numero di byte diverso dall'atteso");
        }
    }

    closesocket(sock);
    clearwinsock();
    return 0;

}