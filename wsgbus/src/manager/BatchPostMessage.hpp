#ifndef BatchPostMessage_hpp
#define BatchPostMessage_hpp

#include <vector>
#include <memory>
#include <iostream>


template <typename T>
using OnBatchMessaage = std::function<void(std::shared_ptr<std::vector<T>>&)>;



template <typename T>
class BatchPostMessage {
    public :
    explicit BatchPostMessage(size_t size)
     : batchSize(size)
     , messages(std::make_shared<std::vector<T>>())
    {
        messages->reserve(size);
    };
    
public:
    void add(const T& t) {
        messages->push_back(t);
        flushIfOverBatchSize();
    }
    
    void flush() {
        if (messages->size() > 0) {
            std::shared_ptr<std::vector<T>> batchMessages;
            {
              // std::lock_guard<std::mutex> lock(mutex); 
               batchMessages = messages;
               messages = std::make_shared<std::vector<T>>();
            }
            if (_onBatchMessaage != nullptr) {
                _onBatchMessaage(batchMessages);
            }
        }
    }
    
    void setOnBatchMessaage(OnBatchMessaage<T> action) {
        _onBatchMessaage = action;
    }
    
private:
    void flushIfOverBatchSize() {
        if (messages->size() >= batchSize) {
            flush();
        }
    }
    
private:
    size_t batchSize;
    std::mutex mutex;
    OnBatchMessaage<T> _onBatchMessaage = nullptr;
    std::shared_ptr<std::vector<T>> messages;
};

#endif /* BatchPost_hpp */
