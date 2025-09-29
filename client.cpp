/*
	Original author of the starter code
    Tanzir Ahmed
    Department of Computer Science & Engineering
    Texas A&M University
    Date: 2/8/20
	
	Please include your Name, UIN, and the date below
	Name: Sam Garces
	UIN: 934005512
	Date: 9/28/2025
*/
#include "common.h"
#include "FIFORequestChannel.h"
#include <stdio.h>
#include <algorithm> 
#include <sys/wait.h>
#include <fstream>    
#include <iomanip>

using namespace std;


int main (int argc, char *argv[]) {
	int opt;
	int p = -1;
	double t = -1;
	int e = -1;
	int m = MAX_MESSAGE;
	bool new_chan = false;
	vector<FIFORequestChannel*> channels;

	string filename = "";
	while ((opt = getopt(argc, argv, "p:t:e:f:m:c")) != -1) {
		switch (opt) {
			case 'p':
				p = atoi (optarg);
				break;
			case 't':
				t = atof (optarg);
				break;
			case 'e':
				e = atoi (optarg);
				break;
			case 'f':
				filename = optarg;
				break;
			case 'm':
				m = atoi(optarg);
				break;
			case 'c':
				new_chan = true;
				break;
		}
	}

	//give arguments for server
	//server needs './server', '-m', '<val for -m arg>', 'NULL'
	//fork
	//In the child, run execvp using the server arguments.

	pid_t pid = fork();

	if (pid < 0){
		perror("fork failed");
		exit(1);
	}

	if (pid == 0){
		//child process
		string m_str = to_string(m);
		char* args[] = { (char*)"./server", (char*)"-m", (char*)m_str.c_str(), NULL };
		execvp(args[0], args);

		perror("execvp failed");
		exit(1);
	}

	else{
		//parent process
		//wait(NULL);
	}

    FIFORequestChannel* cont_chan = new FIFORequestChannel("control", FIFORequestChannel::CLIENT_SIDE);
	channels.push_back(cont_chan);

	if (new_chan){
		//send new channel request to service
		MESSAGE_TYPE nc = NEWCHANNEL_MSG;
    	cont_chan->cwrite(&nc, sizeof(MESSAGE_TYPE));
		//create a variable to hold the name
		char newchanname[100];
		//cread the response from the server
		cont_chan->cread(newchanname, sizeof(newchanname));
		//call the FIFORequestChannel constructor with the name from the server
		//recommend dynamically creating channel
		FIFORequestChannel* newchan = new FIFORequestChannel(newchanname, FIFORequestChannel::CLIENT_SIDE);
		channels.push_back(newchan);
	}

	FIFORequestChannel* chan = channels.back();

	char buf[MAX_MESSAGE]; // 256
	//single datapoint, only run p,t,e != -1
	if (p != -1 && t != -1 && e != -1){
		datamsg x(p,t,e); 
		memcpy(buf, &x, sizeof(datamsg));
		chan->cwrite(buf, sizeof(datamsg)); // question
		double reply;
		chan->cread(&reply, sizeof(double)); //answer
		//cout << "For person " << p << ", at time " << t << ", the value of ecg " << e << " is " << reply << endl;
		cout << "For person " << p
     	<< ", at time " << fixed << setprecision(3) << t
     	<< ", the value of ecg " << e
     	<< " is " << fixed << setprecision(2) << reply
     	<< endl;
	}
    
	else if (p != -1){
		//request 1000 datapoints
		ofstream outfile("received/x1.csv");
		
		for (int i = 0; i < 1000; i++) {
			double time_val = i * 0.004; // sampling interval
			double ecg_vals[2];

			for (int ecg = 1; ecg <= 2; ecg++) { //loops for ecg 1 and 2
				datamsg x(p, time_val, ecg); //makes struct with arguments
				memcpy(buf, &x, sizeof(datamsg)); //takes datamsg struct and puts its raw bytes in buffer (buf)
				chan->cwrite(buf, sizeof(datamsg)); //writes request and server looks up requested ecg value in dataset
				chan->cread(&ecg_vals[ecg-1], sizeof(double)); //waits for server to respond, stores value in ecg_vals[0] or ecg_vals[1]
        	}

			// write to CSV
			outfile << time_val << "," << ecg_vals[0] << "," << ecg_vals[1] << "\n";
    	}

    	outfile.close();
	}


    // sending a non-sense message, you need to change this
	if (!filename.empty()){
		filemsg fm(0, 0);
		string fname = filename;
		
		int len = sizeof(filemsg) + (fname.size() + 1);
		char* buf2 = new char[len];
		memcpy(buf2, &fm, sizeof(filemsg));
		strcpy(buf2 + sizeof(filemsg), fname.c_str());
		chan->cwrite(buf2, len);  // I want the file length;

		int64_t filesize = 0;
		chan->cread(&filesize, sizeof(int64_t));

		char* buf3 = new char[m];
		ofstream outfile(("received/" + fname).c_str(), ios::binary);

		int64_t offset = 0;
		// send full chunks
		while (offset < filesize - m) {
			filemsg fm_chunk(offset, m);
			memcpy(buf2, &fm_chunk, sizeof(filemsg));
			strcpy(buf2 + sizeof(filemsg), fname.c_str());
			chan->cwrite(buf2, len);
			chan->cread(buf3, m);
			outfile.write(buf3, m);
			offset += m;
		}

		// handle last (possibly smaller) chunk
		int64_t lastChunk = filesize - offset;
		if (lastChunk > 0) {
			filemsg fm_last(offset, lastChunk);
			memcpy(buf2, &fm_last, sizeof(filemsg));
			strcpy(buf2 + sizeof(filemsg), fname.c_str());
			chan->cwrite(buf2, len);
			chan->cread(buf3, lastChunk);
			outfile.write(buf3, lastChunk);
		}

		outfile.close();
		delete[] buf2;
		delete[] buf3;
	}	
	//close and delete channels
	/*if (new_chan){
		for (auto c : channels) {
			MESSAGE_TYPE q = QUIT_MSG;
			c->cwrite(&q, sizeof(MESSAGE_TYPE));  
			delete c;                             
		}
		channels.clear();
	}*/
	for (auto c : channels) {
		MESSAGE_TYPE q = QUIT_MSG;
		c->cwrite(&q, sizeof(MESSAGE_TYPE));
		delete c;
	}
	channels.clear();

	
	// closing the channel    
    //MESSAGE_TYPE q = QUIT_MSG;
    //chan.cwrite(&q, sizeof(MESSAGE_TYPE));
	cout << "Client-side is done and exited" << endl;
	int status = 0;
	waitpid(pid, &status, 0);
	return 0;

}
