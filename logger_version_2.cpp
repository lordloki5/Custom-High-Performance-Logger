#include <thread>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <queue>
#include <string>
#include <mutex>

enum class LogLevel { INFO, WARN, ERROR };


// Where relaxed is safe
// When a thread is reading/writing its own index variable, no synchronization is needed.
// Example:
// Producer reading head_ (its own variable): relaxed ✅
// Consumer reading tail_ (its own variable): relaxed ✅

// The rule of thumb

// Producer stores head with release.
// Consumer loads head with acquire.
// Consumer stores tail with release.
// Producer loads tail with acquire.
// All self-owned index loads/stores can be relaxed.
// This is the minimal ordering to ensure correctness without slowing everything down.


template< typename T, size_t Capacity>
class SPSC{
    private:
        std::array<T, Capacity> buffer_; // should be a power of two
        alignas(64) std::atomic<size_t> head_;
        alignas(64) std::atomic<size_t> tail_;

    public:
        SPSC() : head_{0} , tail_{0}{}

        // Between front() and pop(), another thread could interfere.
        // That’s why we often combine them into one atomic step → safer.
        
        bool push(const T& value) { //same as because Capacity is power of two :(head + 1) % Capacity;
            size_t head = head_.load(std::memory_order_acquire);
            size_t next_head = (head + 1) % Capacity;
            if (next_head == tail_.load(std::memory_order_acquire)) {
                return false;  // Full, drop
            }
            buffer_[head] = value;
            head_.store(next_head, std::memory_order_release);
            return true;
        }

        bool pop(T& value) {
            size_t tail = tail_.load(std::memory_order_acquire);
            if (tail == head_.load(std::memory_order_acquire)) {
                return false;  // Empty
            }
            value = buffer_[tail];
            tail_.store((tail + 1) % Capacity, std::memory_order_release);
            return true;
        }

        bool empty() const {
            return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
        }

        

};

class Logger{

    private:
        std::ofstream file_;
        SPSC<std::string , 1024> queue_;
        std::mutex mtx_;
        std::condition_variable cv_;
        bool running_ =true;
        std::thread worker_;
        void worker_thread(){
            while(1){
                {   if(!running_)break;
                    std::unique_lock<std::mutex> ul(mtx_);
                    cv_.wait(ul, [this]{return !running_ || !queue_.empty();});
                    if (!running_ && queue_.empty()) return;
                    std::string msg;
                    if(queue_.pop(msg)){
                        file_<<msg;
                        file_.flush();
                    }
                    ul.unlock();
                }

            }
            std::unique_lock<std::mutex> lock(mtx_);
            while(!queue_.empty()){
                std::string msg;
                if(queue_.pop(msg)){
                    file_<<msg;
                    file_.flush();
                }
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
            worker_.join(); 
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

void task(Logger &logger){// it has to be pass by reference , because thread field cannot be copied
    for (unsigned long long i = 0; i < 10000000; ++i) {
        logger.log(LogLevel::INFO, "Test message " + std::to_string(i));
    }
}


int main() {
    Logger logger("log.txt");
    std::thread t1(task , std::ref(logger));
    std::thread t2(task , std::ref(logger));
    t1.join();
    t2.join();
    return 0;
}
