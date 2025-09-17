#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/epoll.h>
#include <assert.h>
#include <string.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#define RMAX 4096
#define HMAX 1024
#define BMAX 1024

static int allReads[HMAX];
static char request[RMAX+1];//stores request from client

static int HSIZE = 0;
static char header[HMAX]; //HTTP response header

static int BSIZE = 0;
static char body[BMAX+1]; //body of HTTP response 

static char dataBody[BMAX+1]; //stores the data from /data request
static int storeDataSize = 0;

//this ensures that the entire message is sent
static void send_data(int clientfd, char buf[], int size)
{
    ssize_t amt, total = 0;
    do{
    	amt = send(clientfd, buf + total, size - total, 0);
	total += amt;
    } while (total < size);
}

//call this function when HTTP header and body are correctly prepared
static void send_response(int clientfd)
{
    send_data(clientfd, header, HSIZE);
    send_data(clientfd, body, BSIZE);
}

static void handleRequest(int clientfd)
{
  ssize_t nBytes = recv(clientfd, request, RMAX+1,0);

  request[nBytes] = '\0';

  char method[HMAX] = {0};
  char url[HMAX] = {0};

  sscanf(request, "%s %s", method, url);
  
  //test cases 2 and 3
  if (strcmp(method, "GET") == 0){
        if (strcmp(url, "/hello") == 0){
                snprintf(header, HMAX, "HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\n");
                snprintf(body, BMAX, "greetings");
                HSIZE = strlen(header);
                BSIZE = strlen(body);
        }
	else if (strcmp(url, "/headers") == 0){
		char *afterReqLine = strstr(request, "\r\n");
		afterReqLine += 2;

		char * redir;
		if((redir = strstr(afterReqLine, "\r\n\r\n"))!= NULL){
			*redir = '\0';
			char *reqHeader = afterReqLine;
			char *reqBody = redir + 4;

			int sizeReqHdr = strlen(reqHeader);
			
			snprintf(body, BMAX+1,"%s", reqHeader);
			BSIZE = strlen(body);	
			
			//test case 4, invalid request header size
			if (strlen(reqHeader) > 1024){
				snprintf(body, BMAX,'\0');
                BSIZE = strlen(body);
				snprintf(header,HMAX, "HTTP/1.1 413 Request Entity Too Large\r\n\r\n");
                HSIZE = strlen(header);
			}
			else{
				snprintf(header,HMAX, "HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n", sizeReqHdr);
		       	HSIZE = strlen(header);
			}
		
		}
		//test case 4, bad request 400
		else{
			snprintf(header,HMAX, "HTTP/1.1 400 Bad Request\r\n\r\n");
            HSIZE = strlen(header);
			snprintf(body, BMAX,'\0');
            BSIZE = strlen(body);	
		}
	}
	else if (strcmp(url, "/stored") == 0){
		char *reqBody = dataBody; //use the /data request body data of using /stored request body
		int sizeReqBody = storeDataSize;
		
		if(sizeReqBody == 0){

			snprintf(body, BMAX+1, "%s", "(NULL)");
			BSIZE = strlen(body);
		}
		else{
			memcpy(body, reqBody, sizeReqBody);
			BSIZE = sizeReqBody;
		}
		snprintf(header,HMAX, "HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n", BSIZE);
		HSIZE = strlen(header);

       }
       else{
	  
			char *relPath = url;

			if (relPath[0] == '/') {
				relPath++; 
			}

			int readfile = open(relPath, O_RDONLY);

			allReads[clientfd] = readfile;

			struct stat buf;
			fstat(readfile, &buf);

			if(readfile == -1 || S_ISDIR(buf.st_mode)) {
				snprintf(header,HMAX, "HTTP/1.1 404 Not Found\r\n\r\n");
				HSIZE = strlen(header);
				snprintf(body, BMAX,'\0');
				BSIZE = strlen(body);

				send_response(clientfd);
				close(readfile);
				close(clientfd); 
				return;
			}

			snprintf(header,HMAX, "HTTP/1.1 200 OK\r\nContent-Length: %ld\r\n\r\n",buf.st_size);
			HSIZE = strlen(header);

			send_data(clientfd, header, HSIZE);

			return;
       }
		
  }
  else if (strcmp(method, "POST")==0){
  	if (strcmp(url, "/data") == 0){

			char *afterReqLine = strstr(request, "\r\n");
					afterReqLine += 2;

			char * redir;
			if((redir = strstr(afterReqLine, "\r\n\r\n"))!= NULL){
					*redir = '\0';
					char *reqHeader = afterReqLine;
					char *reqBody = redir + 4;

			int sizeReqBody = strlen(reqBody);
		
			char * contentLength;
			char * token;
			
			int tokenInt = 0;
			if((contentLength = strstr(afterReqLine, "Content-Length:"))!= NULL){
				contentLength +=15;
				token = strtok(contentLength, "\r\n");//stores actual length
				tokenInt = atoi(token);
			}	
			else{
				 BSIZE = snprintf(body, BMAX+1, "%s", "(NULL)");
				 HSIZE = snprintf(header,HMAX, "HTTP/1.1 200 OK\r\nContent-Length: 6\r\n\r\n");
				 send_response(clientfd);
				 return;
			}
			
			//if the body is equal to or longer than specified, only write byte number from header
			int finalByteSize = 0;
			
			if (tokenInt > 1024){
				memset(body, 0, BMAX+1);
				BSIZE = 0;
                                
				snprintf(header,HMAX, "HTTP/1.1 413 Request Entity Too Large\r\n\r\n");
                HSIZE = strlen(header);
            }
			else{
			
				if(tokenInt == 0){
					char * datatosend = "(NULL)";
					memcpy(body, datatosend, 6);
					BSIZE = strlen(body);

				}
				else{
					memcpy(body, reqBody, tokenInt);
					BSIZE = tokenInt;

				}

				memset(dataBody, 0, BMAX+1);
				memcpy(dataBody, body, BSIZE);
				
				storeDataSize = BSIZE;
				snprintf(header,HMAX, "HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n", BSIZE);
				HSIZE = strlen(header);
			}
	 	}
	}
	else{
	 	snprintf(header,HMAX, "HTTP/1.1 400 Bad Request\r\n\r\n");
		HSIZE = strlen(header);
		snprintf(body, BMAX,'\0');
		BSIZE = strlen(body);
		
	}

  }
  else if(strlen(method) > 4){
  	snprintf(header,HMAX, "HTTP/1.1 400 Bad Request\r\n\r\n");
	HSIZE = strlen(header);
	snprintf(body, BMAX,'\0');
	BSIZE = strlen(body);

  }
  
  send_response(clientfd);
  close(clientfd);
}


static int open_listenfd(int port)
{
    int listenfd = socket(AF_INET, SOCK_STREAM, 0); //returns file descriptor for the socket
    int optval = 1;
    setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));

    static struct sockaddr_in server; //specifies socket address
    server.sin_family = AF_INET;
    server.sin_port = htons(port); //specifies the port number (encoded in network byte order)
    inet_pton(AF_INET, "127.0.0.1", &(server.sin_addr)); //specifies IP address of the host

    bind(listenfd, (struct sockaddr*)&server, sizeof(server)); //informs the kernel that you wwant to bind the socket listenfd to this socket address
	
    listen(listenfd, 10); //makes system call
    
    return listenfd;
}

static int accept_connection(int listenfd)
{    
    static struct sockaddr_in client;
    static socklen_t csize;
    memset(&client, 0x00, sizeof(client));
    memset(&csize, 0x00, sizeof(csize));
    
    int clientfd = accept(listenfd, (struct sockaddr*)&client, &csize);
    return clientfd;//returns client file descriptor
}

int
main(int argc, char * argv[])
{

    assert(argc == 2); //ensures there are command line arguments
    int port = atoi(argv[1]); //port number
    
    int listenfd = open_listenfd(port); //listening socket

    //NEW CONTENT FOR TEST CASE 9/10
    int epfd = epoll_create1(0);

    static struct epoll_event Event;
    memset(&Event, 0x00, sizeof(Event));
    Event.events = EPOLLIN;
    Event.data.fd = listenfd;

    epoll_ctl(epfd, EPOLL_CTL_ADD, listenfd, &Event);
    
    static struct epoll_event event_list[HMAX];

    while(1){
	    int nfds = epoll_wait(epfd, event_list, HMAX, -1);
	    for (int i = 0; i < nfds; i++){

			int fd = event_list[i].data.fd;
			if (event_list[i].events == EPOLLIN){
				if(fd == listenfd){
					//listenfd ready for reading
					int clientfd = accept_connection(listenfd); //client's socket file

					memset(&Event, 0x00, sizeof(Event));
					Event.events = EPOLLIN;
					Event.data.fd = clientfd;
					
					epoll_ctl(epfd, EPOLL_CTL_ADD, clientfd, &Event);
				}
				else{
					//client ready for reading
					epoll_ctl(epfd, EPOLL_CTL_DEL, fd, &Event);
					
					handleRequest(fd);
				
					memset(&Event, 0x00, sizeof(Event));
					Event.events = EPOLLOUT;
					Event.data.fd = fd;
					epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &Event);
								
				}
			}
			else{
			//EPOLLOUT -> client ready for writing
				
				BSIZE = read(allReads[fd], body, BMAX);
				if (BSIZE > 0){
					body[BSIZE]='\0';
					send_data(fd, body, BSIZE);		 
				
				}
				else{	 
				
					epoll_ctl(epfd, EPOLL_CTL_DEL, fd, &Event);
					close(allReads[fd]);
					close(fd);
				}

			}
	    }
    }

    return 0;
}
