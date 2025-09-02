# iron_crown_server
Server repo for iron crown

client side: https://github.com/pieroszek/iron_crown

If you wanna host the server here is the code, its a program that need a port to listen on, once running clients will put int ./game IP PORT the ip can be 127.0.0.1 for testing server doesnt take args

still a work in progress

``  echo "main.c" | entr -r sh -c 'clear && gcc main.c -o server -lpthread && ./server' `` 

## how im running it

i have it in a google cloud vm. 
Its a micro instance, all you gotta do is add firewall rules for the tcp port to staffic can get in and out and possibly inside the instance if it still doesnt work. Also make sure to download lpthread. 


