#define _CRT_SECURE_NO_WARNINGS //evita i warning di VS su funzioni "unsafe" tipo strcpy, sprintf, ecc.

#if defined WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
typedef int socklen_t;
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

#define DEFAULT_PORT 27015
#define QLEN 5
#define BUFFER_SIZE 512

void clearwinsock() {
    #if defined WIN32
        WSACleanup();
    #endif
}

void errorhandler(const char *msg) {
    fprintf(stderr, "%s\n", msg);
}

/*Riceve esattamente len byte (TCP è uno stream: una recv può restituirne meno).
  Ritorna 1 se ok, 0 se il peer ha chiuso, -1 in caso di errore.*/
  int recv_all(int sock, char *buf, int len) {
    int received = 0;
    while(received < len) {
        int n = recv(sock, buf + received, len-received, 0);
        if(n==0) return 0;
        if(n<0) return -1;
        received+=n;
    }
    return 1;
  }

int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;
    if(argc>1) port=atoi(argv[1]);
    if(port<1 || port>65535) {
        errorhandler("Numero di porta non valido!");
        return -1;
    } 
    //Inizializzazione di Winsock (solo su Windows)
    #if defined WIN32
    WSADATA wsa_data;
    if(WSAStartup(MAKEWORD(2,2), &wsa_data) != 0) {
        errorhandler("Errore in WSASTARTUP()");
        return -1;
    }
    #endif
    
    //Creazione della socket di ascolto
    int server_socket=socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
    if(server_socket<0) {
        errorhandler("Creazione socket fallita");
        clearwinsock();
        return -1;
    }
    
    //Indirizzo del server
    struct sockaddr_in sad;
    memset(&sad, 0, sizeof(sad));
    sad.sin_family=AF_INET;
    sad.sin_addr.s_addr=htonl(INADDR_ANY);
    sad.sin_port=htons((unsigned short)port);

    if(bind(server_socket, (struct sockaddr *)&sad, sizeof(sad))<0) {
        errorhandler("bind() fallita");
        closesocket(server_socket);
        clearwinsock();
        return -1;
    }

    if(listen(server_socket, QLEN)<0) {
        errorhandler("listen() fallita");
        closesocket(server_socket);
        clearwinsock();
        return -1;
    }

    printf("Server in ascolto sulla porta %d...\n", port);

    //Il server rimane sempre in ascolto
    while(1) {
        struct sockaddr_in cad;
        socklen_t client_len=sizeof(cad);
        int client_socket=accept(server_socket, (struct sockaddr *)&cad, &client_len);
        if(client_socket<0) {
            errorhandler("accept() fallita");
            continue;
        }

        printf("Connesso con il client il cui nome IP: %s\n", inet_ntoa(cad.sin_addr));
        
        //Connessione tra server e client avvenuta
        const char *welcome="Connessione avvenuta!";
        if(send(client_socket, welcome, (int)strlen(welcome)+1, 0) != (int)strlen(welcome)+1) {
            errorhandler("send() ha inviato un numero di byte diverso dall'atteso");
            closesocket(client_socket);
            continue;
        }

        //Ciclo di servizio del client
        while(1) {
            //Ricevo 3 interi (3x4 byte) in network byte order
            int32_t nums[3];
            int r=recv_all(client_socket, (char *)nums, sizeof(nums));
            if(r<=0) {
                if(r<0) errorhandler("recv() fallita");
                break; //client disconnesso o errore
            }

            int32_t n1=(int32_t)ntohl((uint32_t)nums[0]);
            int32_t n2=(int32_t)ntohl((uint32_t)nums[1]);
            int32_t n3=(int32_t)ntohl((uint32_t)nums[2]);
            int32_t res=n1+n2-n3;

            printf("la somma di %d+%d-%d=%d\n", n1, n2, n3, res);

            char out[BUFFER_SIZE];
            if(res==100) strcpy(out, "QUIT");
            else sprintf(out, "%d", res);

            int len=(int)strlen(out)+1;
            if(send(client_socket, out, len, 0)!=len) {
                errorhandler("send() ha inviato un numero di byte inatteso");
                break;
            }

            if(res==100) break; //il client chiuderà la connessione           
        }
        closesocket(client_socket);
        printf("Connessione chiusa, server di nuovo in ascolto.\n");
    }
    //Non raggiunto
    closesocket(server_socket);
    clearwinsock();
    return 0;
}