# locker
a lock tool for linux

## what it does

- it locks your screen and keeps your processes running in the background while you dont look at your PC
- it cant be killed unless whoever tries to access knows the root password or your user password or password of any user with root access
- if you dont enter your password you cant turn it off

# compilation
requirements: linux-pam, libx11, clang

first run
`git clone https://github.com/sbusiedcake7945/locker.git && cd locker`

then run
`clang++ locker.cpp -o locker -lX11 -lpam -std=c++11`

and if you want run
`cp ./locker /usr/bin`
