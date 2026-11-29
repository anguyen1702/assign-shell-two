#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <wait.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>

#define BSIZE 256

/***********************************************************************
 * This starter shell implements a simple shell that implements:
 * 
 * (1) An internal EXIT command that exits the shell.
 * (2) Executes a external program without any command line arguments
 * 
 ***********************************************************************/

pid_t currChild = 0;
void handlingSigint(int sig){
    if(currChild > 0){
        kill(currChild, SIGINT);
    }
    write(STDOUT_FILENO, "\n", 1);
}

int main(int argc, char *argv[]){
    char buffer[BSIZE];
    pid_t child;
    int status;
    char *args[10]={"",NULL};

    signal(SIGINT, handlingSigint);
    while(1){
        printf("shell> ");
        if(fgets(buffer,BSIZE-1,stdin) == NULL){
            break;
        }
        
        buffer[(strlen(buffer)-1)]='\0';  //Remove NewLine

        if(strchr(buffer, '|') != NULL){
            char *commands[10];
            char *args[10][10];
            int cmdCount = 0;

            //split commands
            char *savecmd;
            char *cmd = strtok_r(buffer, "|", &savecmd);

            while(cmd != NULL && cmdCount < 10){
                commands[cmdCount] = cmd;
                cmdCount++;
                cmd = strtok_r(NULL, "|", &savecmd);
            }
            //Parses arguments for each command
            for(int j = 0; j < cmdCount; j++){
                int i = 0;
                char *saveArgs;
                char *token = strtok_r(commands[j], " ", &saveArgs);
                
                while(token != NULL && i < 9){
                    args[j][i] = token;
                    i++;
                    token = strtok_r(NULL, " ", &saveArgs);
                }
                args[j][i] = NULL;
            }

            //Create pipeline
            int pipefd[2];
            int prevRead = -1;

            pid_t pids[10];
            for(int j = 0; j < cmdCount; j++){
                //Create pipe until the last command
                if(j < cmdCount - 1){
                    if(pipe(pipefd) == -1){
                        perror("pipe failed");
                        break;
                    }
                }
                pids[j] = fork();
                if(pids[j] == 0){ //Child process
                    if(prevRead != -1){
                        dup2(prevRead, STDIN_FILENO);
                    }
                    if(j < cmdCount - 1){
                        dup2(pipefd[1], STDOUT_FILENO);
                    }
                    if(prevRead != -1){
                        close(prevRead);
                    }
                    if(j < cmdCount - 1){
                        close(pipefd[0]);
                        close(pipefd[1]);
                    }
                    execvp(args[j][0], args[j]);
                    perror("Command failed");
                    exit(1);
                }else if(pids[j] > 0){ // Parent process
                    if(prevRead != -1){
                        close(prevRead);
                    }
                    if(j < cmdCount - 1){
                        close(pipefd[1]);
                        prevRead = pipefd[0];
                    }
                }else{
                    perror("fork failed");
                    break;
                }
            }
            //Wait for all children
            for(int j = 0l; j < cmdCount; j++){
                waitpid(pids[j], NULL, 0);
            }
            
            continue;
        }

        int i = 0;
        char *token = strtok(buffer, " ");
        while(token != NULL){
            args[i] = token;
            i++;
            token = strtok(NULL, " ");
        }
        args[i] = NULL;
        if(args[0] == NULL){
            continue;
        }
        //Redirection
        char *inFile = NULL;
        char *outFile = NULL;
        for(int j = 0; args[j] != NULL; j++){
            if(strcmp(args[j], ">") == 0){
                outFile = args[j+1];
                args[j] = NULL;
            }else if(strcmp(args[j], "<") == 0){
                inFile = args[j+1];
                args[j] = NULL;
            }
        }

        
        //** Internal Command **
        if(strcmp(args[0],"exit")==0){
            break;
        }else if(strcmp(args[0], "cd")==0){
            if(args[1] == NULL){
                fprintf(stderr, "Missing directory\n");
            }else if(chdir(args[1]) != 0){
                perror("cd failed");           
            }
            continue;
        }

        //** External Command **
        child = fork();
        if(child==0){
            //*** Child Process ***
            //Input Redirection
            if(inFile != NULL){
                int fd = open(inFile, O_RDONLY);
                if(fd < 0){
                    perror("open input failed");
                    exit(1);
                }
                dup2(fd, STDIN_FILENO);
                close(fd);
            }
            //Output Redirection
            if(outFile != NULL){
                int fd = open(outFile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if(fd < 0){
                    perror("open failed");
                    exit(1);
                }
                dup2(fd, STDOUT_FILENO);
                close(fd);
            }
            execvp(args[0],args);
            perror("Command failed");
            exit(0);
        }else if(child > 0){
            //*** Parent Process **
            currChild = child;
            waitpid(child,&status,0);
            currChild = 0;
        }else{
            perror("fork failed");
        }

    }
    return 0;
}