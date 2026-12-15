#define _CRT_SECURE_NO_WARNINGS

#if defined WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
typedef int socklen_t;
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#define closesocket close
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUFFER_SIZE 512
#define TIMEOUT_SEC 5

void clearwinsock() {
#if defined WIN32
    WSACleanup();
#endif
}

void errorhandler(const char *msg) {
    fprintf(stderr, "%s\n", msg);
}

/* Timeout in ricezione: evita che il client resti bloccato se un datagramma si perde */
void set_recv_timeout(int sock, int seconds) {
#if defined WIN32
    DWORD ms = seconds * 1000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&ms, sizeof(ms));
#else
    struct timeval tv;
    tv.tv_sec = seconds;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif
}

int main(void) {
#if defined WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        errorhandler("Errore in WSAStartup()");
        return -1;
    }
#endif

    // Lettura di nome host e porta da tastiera
    char hostname[256];
    int port;

    printf("Inserisci il nome dell'host del server: ");
    if (scanf("%255s", hostname) != 1) {
        errorhandler("nome host non valido");
        clearwinsock();
        return -1;
    }
    printf("Inserisci la porta del server: ");
    if (scanf("%d", &port) != 1 || port < 1 || port > 65535) {
        errorhandler("numero di porta non valido");
        clearwinsock();
        return -1;
    }
    { int c; while ((c = getchar()) != '\n' && c != EOF); }

    // Risoluzione del nome (funziona anche con un IP o con "localhost")
    struct hostent *host = gethostbyname(hostname);
    if (host == NULL) {
        errorhandler("impossibile risolvere il nome dell'host");
        clearwinsock();
        return -1;
    }

    struct sockaddr_in sad;
    memset(&sad, 0, sizeof(sad));
    sad.sin_family = AF_INET;
    memcpy(&sad.sin_addr, host->h_addr_list[0], host->h_length);
    sad.sin_port = htons((unsigned short)port);

    int sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        errorhandler("creazione della socket fallita");
        clearwinsock();
        return -1;
    }
    set_recv_timeout(sock, TIMEOUT_SEC);

    char buf[BUFFER_SIZE];
    struct sockaddr_in from;
    socklen_t from_len;
    int n;

    // 1) Messaggio iniziale
    const char *hello = "Hello";
    if (sendto(sock, hello, (int)strlen(hello), 0, (struct sockaddr *)&sad, sizeof(sad)) != (int)strlen(hello)) {
        errorhandler("sendto() ha inviato un numero di byte diverso dall'atteso");
        closesocket(sock);
        clearwinsock();
        return -1;
    }

    // 4) Ricezione di "OK"
    from_len = sizeof(from);
    n = recvfrom(sock, buf, BUFFER_SIZE - 1, 0, (struct sockaddr *)&from, &from_len);
    if (n <= 0) {
        errorhandler("nessuna risposta dal server (timeout o errore)");
        closesocket(sock);
        clearwinsock();
        return -1;
    }
    buf[n] = '\0';
    printf("%s\n", buf);

    // 5-8) Ciclo di invio stringhe, fino alla stringa vuota
    while (1) {
        printf("Inserisci una stringa (vuota per terminare): ");
        if (fgets(buf, BUFFER_SIZE, stdin) == NULL) break;
        buf[strcspn(buf, "\r\n")] = '\0';

        if (buf[0] == '\0') break;   // stringa vuota: termina

        int len = (int)strlen(buf);
        if (sendto(sock, buf, len, 0, (struct sockaddr *)&sad, sizeof(sad)) != len) {
            errorhandler("sendto() ha inviato un numero di byte diverso dall'atteso");
            break;
        }

        from_len = sizeof(from);
        n = recvfrom(sock, buf, BUFFER_SIZE - 1, 0, (struct sockaddr *)&from, &from_len);
        if (n <= 0) {
            errorhandler("nessuna risposta dal server (timeout o errore)");
            continue;
        }
        buf[n] = '\0';

        // 7) Visualizza ogni vocale maiuscola ricevuta
        printf("Stringa ricevuta: %s\n", buf);
        printf("Vocali maiuscole: ");
        for (int i = 0; buf[i]; i++)
            if (strchr("AEIOU", buf[i]))
                printf("%c ", buf[i]);
        printf("\n");
    }

    closesocket(sock);
    clearwinsock();
    return 0;
}