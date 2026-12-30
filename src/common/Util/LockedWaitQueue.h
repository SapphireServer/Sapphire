#pragma once

#include <condition_variable>
#include <mutex>
#include <queue>
#include <utility>

namespace Sapphire::Common::Util
{
  // Empty T marks an exhausted queue. Closing wakes every waiter after queued work drains.
  template< typename T >
  class LockedWaitQueue
  {
  public:
    void push( T value )
    {
      {
        std::lock_guard< std::mutex > lock( m_mutex );
        if( m_closed )
          return;
        m_queue.push( std::move( value ) );
      }
      m_ready.notify_one();
    }

    T waitAndPop()
    {
      std::unique_lock< std::mutex > lock( m_mutex );
      m_ready.wait( lock, [&] { return m_closed || !m_queue.empty(); } );
      return pop();
    }

    T tryPop()
    {
      std::lock_guard< std::mutex > lock( m_mutex );
      return pop();
    }

    void close()
    {
      {
        std::lock_guard< std::mutex > lock( m_mutex );
        m_closed = true;
      }
      m_ready.notify_all();
    }

  private:
    T pop()
    {
      if( m_queue.empty() )
        return {};
      auto value = std::move( m_queue.front() );
      m_queue.pop();
      return value;
    }

    std::mutex m_mutex;
    std::condition_variable m_ready;
    std::queue< T > m_queue;
    bool m_closed = false;
  };
}
