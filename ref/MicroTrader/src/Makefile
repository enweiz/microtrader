#注释

all : *.cpp 
	g++ -Wall -g *.cpp ./md/*.cpp ./order/*.cpp ./strategy/*.cpp ./api/trade/linux64/lib/*.so -std=c++11 -o MicroTrader -I ./Api/ -lpthread
clean : 
	rm -f *.o *.out ./tcpmd/*.con ./td/*.con ./udpmd/*.con MicroTrader
