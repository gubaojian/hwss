package com.github.wsg.client.inner.protocol;

import com.alibaba.fastjson2.JSON;
import com.github.wsg.client.ProtocolConstant;
import com.github.wsg.client.inner.protocol.io.ThreadLocalSharedBuffer;
import com.github.wsg.client.inner.protocol.io.Output;
import com.github.wsg.client.inner.protocol.io.StringExt;

import java.nio.charset.StandardCharsets;
import java.util.Base64;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.function.Supplier;

public class PackerProtocol {

    public static boolean enableBinaryKV = true;

    public ThreadLocalSharedBuffer packText(String wsgId, String connId, String message) {
        if (enableBinaryKV) {
            return binaryKVPackText(wsgId,connId, message);
        }
        byte[] bytes =  packJsonText(wsgId,connId, message);
        return ThreadLocalSharedBuffer.createNoneSharedBuffer(bytes);
    }

    public ThreadLocalSharedBuffer packText(String wsgId, String connId, byte[] utf8) {
        if (enableBinaryKV) {
            return binaryKVPackText(wsgId,connId, utf8);
        }
        byte[] bytes =  packJsonText(wsgId,connId, new String(utf8, StandardCharsets.UTF_8));
        return ThreadLocalSharedBuffer.createNoneSharedBuffer(bytes);
    }

    public ThreadLocalSharedBuffer packBinary(String wsgId, String connId, byte[] message) {
        if (enableBinaryKV) {
            return binaryKVPackBinary(wsgId, connId, message);
        }
        byte[] bytes = packJsonBinary(wsgId, connId, message);
        return ThreadLocalSharedBuffer.createNoneSharedBuffer(bytes);
    }

    public byte[] packJsonClose(String wsgId, String connId, String reason) {
        //wsgId放到前面，提升网关解析转发效率和可读性。
        Map<String,String> source = new LinkedHashMap<>();
        source.put(ProtocolConstant.WSGID, wsgId);
        source.put(ProtocolConstant.CONNID, connId);
        source.put(ProtocolConstant.ACTION, ProtocolConstant.ACTION_CLOSE);
        source.put(ProtocolConstant.MSG, reason);
        checkSource(source);
        String packMessage = JSON.toJSONString(source);
        return  packMessage.getBytes(StandardCharsets.UTF_8);
    }

    public  ThreadLocalSharedBuffer binaryKVPackText(String wsgId, String connId, String message) {
        byte[] utf8 = message.getBytes(StandardCharsets.UTF_8);
        return binaryKVPackText(wsgId, connId, utf8);
    }

    public ThreadLocalSharedBuffer binaryKVPackText(String wsgId, String connId, byte[] utf8) {
        byte[] buffer = kvLocalBuffer.get();
        Output output = new Output(buffer, 0);
        //协议头部及版本号
        output.writeByte((byte) 'b');
        output.writeByte((byte) 0);
        //按kv顺序写入内容, 注意k不要重复，unpack中增加相应处理方法。
        output.writeByte((byte) 'w');
        StringExt.writeStringWithCachePool(output, wsgId);
        output.writeByte((byte) 'c');
        StringExt.writeString(output, connId);
        output.writeByte((byte) 'a');
        StringExt.writeStringWithCachePool(output, "t");
        output.writeByte((byte) 'm');
        output.writeBinary(utf8);
        return ThreadLocalSharedBuffer.createSharedBuffer(buffer, 0, output.getPosition());
    }


    public ThreadLocalSharedBuffer binaryKVPackBinary(String wsgId, String connId, byte[] bts) {
        byte[] buffer = kvLocalBuffer.get();
        Output output = new Output(buffer, 0);
        //协议头部及版本号
        output.writeByte((byte) 'b');
        output.writeByte((byte) 0);
        //按kv顺序写入内容, 注意k不要重复，unpack中增加相应处理方法。
        output.writeByte((byte) 'w');
        StringExt.writeStringWithCachePool(output, wsgId);
        output.writeByte((byte) 'c');
        StringExt.writeString(output, connId);
        output.writeByte((byte) 'a');
        StringExt.writeStringWithCachePool(output, "b");
        output.writeByte((byte) 'm');
        output.writeBinary(bts);
        return ThreadLocalSharedBuffer.createSharedBuffer(buffer, 0, output.getPosition());
    }


    public byte[] packJsonText(String wsgId, String connId, String message) {
        //wsgId放到前面，提升网关解析转发效率和可读性。
        Map<String,String> source = new LinkedHashMap<>();
        source.put(ProtocolConstant.WSGID, wsgId);
        source.put(ProtocolConstant.CONNID, connId);
        source.put(ProtocolConstant.ACTION, ProtocolConstant.ACTION_TEXT_MSG);
        source.put(ProtocolConstant.MSG, message);
        checkSource(source);
        String packMessage = JSON.toJSONString(source);
        return  packMessage.getBytes(StandardCharsets.UTF_8);
    }

    private byte[] packJsonBinary(String wsgId, String connId, byte[] message) {
        String base64Message = Base64.getEncoder().encodeToString(message);
        //wsgId放到前面，提升网关解析转发效率和可读性。
        Map<String,String> source = new LinkedHashMap<>();
        source.put(ProtocolConstant.WSGID, wsgId);
        source.put(ProtocolConstant.CONNID, connId);
        source.put(ProtocolConstant.ACTION, ProtocolConstant.ACTION_TEXT_MSG);
        source.put(ProtocolConstant.MSG, base64Message);
        checkSource(source);
        String packMessage = JSON.toJSONString(source);
        return  packMessage.getBytes(StandardCharsets.UTF_8);
    }

    private void checkSource(Map<String,String> source) {
        if (source.get(ProtocolConstant.WSGID) == null) {
            throw new IllegalArgumentException("wsgId should be in source map");
        }
        if (source.get(ProtocolConstant.CONNID) == null) {
            throw new IllegalArgumentException("connId should be in source map");
        }
        if (source.get(ProtocolConstant.ACTION) == null) {
            throw new IllegalArgumentException("action should be in source map");
        }
        if (source.get(ProtocolConstant.MSG) == null) {
            throw new IllegalArgumentException("msg should be in source map");
        }
    }

    private static final ThreadLocal<byte[]> kvLocalBuffer = ThreadLocal.withInitial(new Supplier<byte[]>() {
        @Override
        public byte[] get() {
            return new byte[96*1024]; //消息最大64kb
        }
    });

}
