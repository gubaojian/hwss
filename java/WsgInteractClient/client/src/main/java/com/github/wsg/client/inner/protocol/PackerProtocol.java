package com.github.wsg.client.inner.protocol;

import com.alibaba.fastjson2.JSON;
import com.github.wsg.client.WsgProtocolConstant;
import com.github.wsg.client.inner.protocol.io.ThreadLocalSharedBuffer;
import com.github.wsg.client.inner.protocol.io.Output;
import com.github.wsg.client.inner.protocol.io.StringExt;
import com.github.wsg.client.message.domain.BinaryMessage;
import com.github.wsg.client.message.domain.CloseMessage;
import com.github.wsg.client.message.domain.TextMessage;

import java.nio.charset.StandardCharsets;
import java.util.Base64;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.function.Supplier;

public class PackerProtocol {

    public static boolean enableBinaryKV = true;

    public ThreadLocalSharedBuffer packText(TextMessage text) {
        if (enableBinaryKV) {
            return binaryKVPackText(text);
        }
        byte[] bytes = packJsonText(text);
        return ThreadLocalSharedBuffer.createNoneSharedBuffer(bytes);
    }


    public ThreadLocalSharedBuffer packBinary(BinaryMessage binary) {
        if (enableBinaryKV) {
            return binaryKVPackBinary(binary);
        }
        byte[] bytes = packJsonBinary(binary);
        return ThreadLocalSharedBuffer.createNoneSharedBuffer(bytes);
    }

    public byte[] packJsonClose(CloseMessage closeMsg) {
        //wsgId放到前面，提升网关解析转发效率和可读性。
        Map<String,String> source = new LinkedHashMap<>();
        source.put(WsgProtocolConstant.WSGID, closeMsg.getWsgId());
        source.put(WsgProtocolConstant.PORT, closeMsg.getPort());
        source.put(WsgProtocolConstant.CONNID, closeMsg.getPort());
        source.put(WsgProtocolConstant.ACTION, WsgProtocolConstant.ACTION_CLOSE);
        source.put(WsgProtocolConstant.MSG, closeMsg.getReason());
        checkSource(source);
        String packMessage = JSON.toJSONString(source);
        return  packMessage.getBytes(StandardCharsets.UTF_8);
    }

    public  ThreadLocalSharedBuffer binaryKVPackText(TextMessage text) {
        byte[] utf8 = text.getMsg().getBytes(StandardCharsets.UTF_8);
        return binaryKVPackText(text, utf8);
    }

    public ThreadLocalSharedBuffer binaryKVPackText(TextMessage text, byte[] utf8) {
        byte[] buffer = kvLocalBuffer.get();
        Output output = new Output(buffer, 0);
        //协议头部及版本号
        output.writeByte((byte) 'b');
        output.writeByte((byte) 0);
        //按kv顺序写入内容, 注意k不要重复，unpack中增加相应处理方法。
        output.writeByte((byte) 'w');
        StringExt.writeStringWithCachePool(output, text.getWsgId());
        output.writeByte((byte) 'p');
        StringExt.writeStringWithCachePool(output, text.getPort());
        output.writeByte((byte) 'c');
        StringExt.writeString(output, text.getConnId());
        output.writeByte((byte) 'a');
        StringExt.writeStringWithCachePool(output, "t");
        output.writeByte((byte) 'm');
        output.writeBinary(utf8);
        return ThreadLocalSharedBuffer.createSharedBuffer(buffer, 0, output.getPosition());
    }


    public ThreadLocalSharedBuffer binaryKVPackBinary(BinaryMessage binary) {
        byte[] buffer = kvLocalBuffer.get();
        Output output = new Output(buffer, 0);
        //协议头部及版本号
        output.writeByte((byte) 'b');
        output.writeByte((byte) 0);
        //按kv顺序写入内容, 注意k不要重复，unpack中增加相应处理方法。
        output.writeByte((byte) 'w');
        StringExt.writeStringWithCachePool(output, binary.getWsgId());
        output.writeByte((byte) 'p');
        StringExt.writeStringWithCachePool(output, binary.getPort());
        output.writeByte((byte) 'c');
        StringExt.writeString(output, binary.getConnId());
        output.writeByte((byte) 'a');
        StringExt.writeStringWithCachePool(output, "b");
        output.writeByte((byte) 'm');
        output.writeBinary(binary.getMsg());
        return ThreadLocalSharedBuffer.createSharedBuffer(buffer, 0, output.getPosition());
    }


    public byte[] packJsonText(TextMessage text) {
        //wsgId放到前面，提升网关解析转发效率和可读性。
        Map<String,String> source = new LinkedHashMap<>();
        source.put(WsgProtocolConstant.WSGID, text.getWsgId());
        source.put(WsgProtocolConstant.PORT, text.getPort());
        source.put(WsgProtocolConstant.CONNID, text.getConnId());
        source.put(WsgProtocolConstant.ACTION, WsgProtocolConstant.ACTION_TEXT_MSG);
        source.put(WsgProtocolConstant.MSG, text.getMsg());
        checkSource(source);
        String packMessage = JSON.toJSONString(source);
        return  packMessage.getBytes(StandardCharsets.UTF_8);
    }

    private byte[] packJsonBinary(BinaryMessage binary) {
        String base64Message = Base64.getEncoder().encodeToString(binary.getMsg());
        //wsgId放到前面，提升网关解析转发效率和可读性。
        Map<String,String> source = new LinkedHashMap<>();
        source.put(WsgProtocolConstant.WSGID, binary.getWsgId());
        source.put(WsgProtocolConstant.PORT, binary.getPort());
        source.put(WsgProtocolConstant.CONNID, binary.getConnId());
        source.put(WsgProtocolConstant.ACTION, WsgProtocolConstant.ACTION_TEXT_MSG);
        source.put(WsgProtocolConstant.MSG, base64Message);
        checkSource(source);
        String packMessage = JSON.toJSONString(source);
        return  packMessage.getBytes(StandardCharsets.UTF_8);
    }

    private void checkSource(Map<String,String> source) {
        if (source.get(WsgProtocolConstant.WSGID) == null) {
            throw new IllegalArgumentException("wsgId should be in source map");
        }
        if (source.get(WsgProtocolConstant.CONNID) == null) {
            throw new IllegalArgumentException("connId should be in source map");
        }
        if (source.get(WsgProtocolConstant.ACTION) == null) {
            throw new IllegalArgumentException("action should be in source map");
        }
        if (source.get(WsgProtocolConstant.MSG) == null) {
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
