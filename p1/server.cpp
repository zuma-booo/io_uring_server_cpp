#include <iostream>
#include <liburing.h>
#include <string>
#include <format>
#include <fcntl.h>
#include <cstring>
#include <memory>

constexpr int BUFF_SIZE = 4096;
constexpr int QUEUE_DEPTH = 48; // number of sqes

enum class UringOpsEnum{
	NOP = 0
};

enum class MsgTypes{
	ERROR = 1,
	SUCCESS,
	INFORMATION
};

struct info{
	UringOpsEnum type;
};

namespace Utils{
	
	void msg(MsgTypes type, std::string_view msg){
		
		if(type == MsgTypes::ERROR) std::cerr << "[-]" << msg << std::endl;

		else if(type == MsgTypes::SUCCESS) std::cout << "[+] " << msg << std::endl;
		
		else if(type == MsgTypes::INFORMATION) std::cout << "[*] " << msg << std::endl;
		
		
		
		return;
	}
	
	bool uring_error(int error){
		msg(MsgTypes::ERROR, std::format("io_uring error: {}", strerror(-error)));
		return false;
	};	
	
};

namespace Uring_ops{
	void add_nop(io_uring& ring){
		io_uring_sqe* sqe = io_uring_get_sqe(&ring);
		if(!sqe){
			Utils::msg(MsgTypes::ERROR, "Invalid sqe!");
			return;
		}
		io_uring_prep_nop(sqe);
		auto* nop_info = new struct info(UringOpsEnum::NOP);
		io_uring_sqe_set_data(sqe, nop_info);
		
		return;
	}
	
	void submit(io_uring& ring){
		int ret = io_uring_submit(&ring);
		if(ret < 0) Utils::uring_error(ret); 
		return;
	}
}

class Server{
	struct io_uring ring{};
	struct io_uring_params params{};
	struct io_uring_sqe* sqe;
	struct io_uring_cqe* cqe;
	int sq_size{};
	char buf[BUFF_SIZE];
	int file_fd = -1;
	int ret = 0;
	
	public:
	
	Server(int psq_size){
		sq_size = psq_size; 
	}
	
	bool init(){
		ret = io_uring_queue_init_params(sq_size, &ring, &params);
		if(ret < 0) return Utils::uring_error(ret);
		return true;
		// we're gonna add more stuff 
	}
	
	bool main_loop(){
		Uring_ops::add_nop(ring);
		Uring_ops::submit(ring);
		
		ret = io_uring_wait_cqe(&ring, &cqe);
		if(ret < 0) return Utils::uring_error(ret);
		struct info* nop_info = reinterpret_cast<struct info*>(io_uring_cqe_get_data(cqe));
		if(nop_info->type != UringOpsEnum::NOP){
			Utils::msg(MsgTypes::ERROR, "Corrupted cqe user data");
			delete nop_info;
			return false;
		}
		delete nop_info;
		Utils::msg(MsgTypes::SUCCESS, "NOP Operation success!");
		
		io_uring_cqe_seen(&ring, cqe);
		return true;
	}
	
	void teardown(){
		io_uring_queue_exit(&ring);
		return;
	}
	

};

int main(){
	Server server{QUEUE_DEPTH};
	if(server.init()) Utils::msg(MsgTypes::SUCCESS, "Io uring initialized!");
	if(!server.main_loop()) return 1;
	server.teardown();
	return 0;
}
