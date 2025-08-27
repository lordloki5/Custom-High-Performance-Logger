#include <thread>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <queue>
#include <string>
#include <mutex>

enum class LogLevel { INFO, WARN, ERROR };

class Logger{
    private:
        
        std::ofstream file_;
        std::queue<std::string> queue_;
        std::mutex mtx_;
        std::condition_variable cv_;
        bool running_ =true;
        std::thread worker_;
        void worker_thread(){
            while(1){
                {   if(!running_)break;
                    std::unique_lock<std::mutex> ul(mtx_);
                    cv_.wait(ul, [this]{return !running_ || !queue_.empty();});
                    file_<<queue_.front();
                    file_.flush();
                    queue_.pop();
                    ul.unlock();
                }

            }
            while(!queue_.empty()){
                file_<<queue_.front();
                file_.flush();
                queue_.pop();
            }
        }

        std::string level_to_string(LogLevel level) {
            switch (level) {
                case LogLevel::INFO: return "INFO";
                case LogLevel::WARN: return "WARN";
                case LogLevel::ERROR: return "ERROR";
                default: return "UNKNOWN";
            }
        }

    public:
        Logger(std::string filename) : file_(filename, std::ios::out | std::ios::app),worker_([this] { worker_thread(); }){
            
        }
        ~Logger() {
            {
                std::unique_lock<std::mutex> lock(mtx_);
                running_ = false;
                cv_.notify_one();
            }
            worker_.join();  // Wait for thread to finish
        }

        void log(LogLevel level, const std::string& message) {
            auto timestamp = std::chrono::system_clock::now();
            std::string formatted = std::format("[{}] [{}] {}\n",
                                                std::chrono::duration_cast<std::chrono::milliseconds>(timestamp.time_since_epoch()).count(),
                                                level_to_string(level), message);
            {
                std::unique_lock<std::mutex> lock(mtx_);
                queue_.push(formatted);
                cv_.notify_one();
            }
        }

};


int main() {
    Logger logger("log.txt");
    for (int i = 0; i < 100000; ++i) {
        logger.log(LogLevel::INFO, "Test message " + std::to_string(i));
    }
    return 0;
}
