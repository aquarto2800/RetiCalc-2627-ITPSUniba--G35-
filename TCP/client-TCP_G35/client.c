#define _CRT_SECURE_NO_WARNINGS //evita i warning di VS su funzioni "unsafe" tipo strcpy, sprintf, ecc.

#if defined WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#define closesocket close
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define BUFFER_SIZE 512
//Funzione per pulire le risorse di Winsock (solo su Windows)
void clearwinsock() {
    #if defined WIN32
        WSACleanup();
    #endif
}
//Funzione per gestire gli errori e stampare un messaggio di errore
void errorhandler(const char *msg) {
    fprintf(stderr, "%s\n", msg);
}

/*Legge una stringa terminata da \0 da una socket TCP (come inviata dal server). 
  Ritorna il numero di byte letti, 0 se il peer ha chiuso, -1 in caso di errore.*/
int recv_string(int sock, char *buf, int size) {
    int i=0;
    while(i<size-1) {
        char c;
        int n=recv(sock, &c, 1, 0);
        if(n==0) return 0; 
        if(n<0) return -1;
        if(c=='\0') break; 
        buf[i++]=c;
    }
    buf[i]='\0';
    return i>0 ? i : -1; 
}

//Funzione per leggere un intero da tastiera con validazione
int32_t read_int(const char *prompt) {
    long value;
    int c;
    while(1) {
        printf("%s", prompt);
        if(scanf("%ld", &value)==1 && value>=INT32_MIN && value<=INT32_MAX) {
            while((c=getchar())!='\n' && c!=EOF); //svuota il buffer di input
            return (int32_t)value;
        }
        printf("Input non valido. Riprova.\n");
        while((c=getchar())!='\n' && c!=EOF); //svuota il buffer di input
    }
}

int main(void) {
    #if defined WIN32
    WSADATA wsa_data;
    if(WSAStartup(MAKEWORD(2,2), &wsa_data) != 0) { 
        errorhandler("Errore in WSASTARTUP()"); 
        return -1;
    }
    #endif

    //Lettura dell'indirizzo IP e della porta del server da tastiera
    char server_ip[64];
    int port;

    printf("Inserisci l'indirizzo IP del server: ");
    if(scanf("%63s", server_ip)!=1) {
        errorhandler("Input non valido");
        clearwinsock();
        return -1;
    }
    printf("Inserisci il numero di porta del server: ");
    if(scanf("%d", &port)!=1 || port<1 || port>65535) {
        errorhandler("Numero di porta non valido");
        clearwinsock();
        return -1;
    }

    { int c; while((c=getchar())!='\n' && c!=EOF); } //svuota il buffer di input

    //Creazione della socket TCP
    int client_socket=socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
    if(client_socket<0) {
        errorhandler("Creazione socket fallita");
        clearwinsock();
        return -1;
    }

    //Indirizzo del server
    struct sockaddr_in sad;
    memset(&sad, 0, sizeof(sad));
    sad.sin_family=AF_INET;
    sad.sin_addr.s_addr=inet_addr(server_ip);
    sad.sin_port=htons((unsigned short)port);
    if(sad.sin_addr.s_addr==INADDR_NONE) {
        errorhandler("Indirizzo IP non valido");
        closesocket(client_socket);
        clearwinsock();
        return -1;
    }

    //Richiesta di connessione al server
    if(connect(client_socket, (struct sockaddr *)&sad, sizeof(sad))<0) {
        errorhandler("Connessione fallita");
        closesocket(client_socket);
        clearwinsock();
        return -1;      
    }

    printf("Connesso al server %s:%d\n", server_ip, port);

    //Ricezione del messaggio di benvenuto dal server
    char buffer[BUFFER_SIZE];
    if(recv_string(client_socket, buffer, BUFFER_SIZE)<=0) {
        errorhandler("Errore nella ricezione del messaggio di benvenuto o il server ha chiuso la connessione");
        closesocket(client_socket);
        clearwinsock();
        return -1;
    }

    printf("Messaggio dal server: %s\n", buffer);

    //Ciclo di invio e ricezione di messaggi
    while(1) {
        int32_t n1 = read_int("Inserisci il primo numero intero: ");
        int32_t n2 = read_int("Inserisci il secondo numero intero: ");
        int32_t n3 = read_int("Inserisci il terzo numero intero: ");

        int32_t numbers[3];
        numbers[0]=(int32_t)htonl(n1);
        numbers[1]=(int32_t)htonl(n2);
        numbers[2]=(int32_t)htonl(n3);

        if(send(client_socket, (char *)numbers, sizeof(numbers), 0) != (int)sizeof(numbers)) {
            errorhandler("send() ha inviato un numero di byte diverso dall'atteso");
            break;
        }

        if(recv_string(client_socket, buffer, BUFFER_SIZE)<=0) {
            errorhandler("Errore nella ricezione della risposta o il server ha chiuso la connessione");
            break;
        }

        printf("Risposta dal server: %s\n", buffer);

        if(strcmp(buffer, "QUIT")==0) {
            printf("Il server ha richiesto la chiusura della connessione.\n");
            break;
        }

        closesocket(client_socket);
        clearwinsock(); 
        return 0;
    }
}
