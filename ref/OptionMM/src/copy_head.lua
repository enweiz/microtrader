local arr = redis.call('zrevrange', KEYS[1], 0, 0, 'WITHSCORES')
if next(arr) ~= nil then
    local key = string.gmatch(arr[1], '[^:]+')()
    redis.call('zadd', KEYS[1], KEYS[2], key..':'..KEYS[2])
else
    redis.call('zadd', KEYS[1], KEYS[2], '0'..':'..KEYS[2])
end;
