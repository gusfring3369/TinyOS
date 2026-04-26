#include "interrupt.h"

#include "logger.h"

namespace tinyos {

const char* interruptTypeName(InterruptType t) {
    switch (t) {
        case InterruptType::TIMER:    return "TIMER";
        case InterruptType::KEYBOARD: return "KEYBOARD";
        case InterruptType::IO:       return "IO";
    }
    return "?";
}

InterruptController::Token InterruptController::registerHandler(InterruptType type,
                                                                InterruptHandler handler) {
    Token tok = next_token_++;
    {
        std::lock_guard<std::mutex> lk(mu_);
        handlers_[static_cast<int>(type)].push_back({tok, std::move(handler)});
    }
    LOG_INFO("INTR") << "registered handler for " << interruptTypeName(type)
                     << " (token=" << tok << ")";
    return tok;
}

bool InterruptController::unregisterHandler(InterruptType type, Token token) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = handlers_.find(static_cast<int>(type));
    if (it == handlers_.end()) return false;
    auto& vec = it->second;
    for (auto h = vec.begin(); h != vec.end(); ++h) {
        if (h->token == token) {
            vec.erase(h);
            return true;
        }
    }
    return false;
}

void InterruptController::triggerInterrupt(InterruptType type, long data) {
    std::vector<InterruptHandler> snapshot;
    InterruptContext ctx;
    {
        std::lock_guard<std::mutex> lk(mu_);
        ctx.type = type;
        ctx.sequence = ++sequence_;
        ctx.data = data;
        counters_[static_cast<int>(type)]++;
        auto it = handlers_.find(static_cast<int>(type));
        if (it != handlers_.end()) {
            snapshot.reserve(it->second.size());
            for (const auto& e : it->second) snapshot.push_back(e.handler);
        }
    }

    if (type != InterruptType::TIMER) {
        // TIMER fires very frequently; logging every tick at INFO would drown
        // the console. We log it at DEBUG inside the scheduler instead.
        LOG_INFO("INTR") << "trigger " << interruptTypeName(type)
                         << " seq=" << ctx.sequence << " data=" << data;
    }

    for (auto& h : snapshot) {
        try {
            h(ctx);
        } catch (const std::exception& e) {
            LOG_ERROR("INTR") << "handler for " << interruptTypeName(type)
                              << " threw: " << e.what();
        } catch (...) {
            LOG_ERROR("INTR") << "handler for " << interruptTypeName(type)
                              << " threw unknown exception";
        }
    }
}

long InterruptController::count(InterruptType type) const {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = counters_.find(static_cast<int>(type));
    return it == counters_.end() ? 0 : it->second;
}

} // namespace tinyos
