package com.github.wsg.client.inner.protocol;

import com.alibaba.fastjson2.JSON;
import com.github.wsg.client.ProtocolConstant;
import com.github.wsg.client.inner.protocol.io.BinaryView;
import com.github.wsg.client.inner.protocol.io.Input;
import com.github.wsg.client.inner.protocol.io.StringExt;

import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.Base64;
import java.util.LinkedHashMap;
import java.util.Map;

public class UnPackerProtocol {



    public Map<String, Object> autoUnPack(ByteBuffer buffer) {
        byte[] bts = buffer.array();
        if (bts[0] == 'b') { //binary
            return binaryKVUnpack(bts);
        } else {
            return jsonUnPack(bts);
        }
    }

    public Map<String, Object> jsonUnPack(String packMessage) {
        Map<String, Object> source = JSON.parseObject(packMessage);
        String action = (String)source.get(ProtocolConstant.ACTION);
        String message = (String) source.get(ProtocolConstant.MSG);
        if (ProtocolConstant.ACTION_BINARY_MSG.equals(action)) {
            byte[] binaryMessage = Base64.getDecoder().decode(message.getBytes(StandardCharsets.UTF_8));
            source.put(ProtocolConstant.MSG, binaryMessage);
        }
        return source;
    }


    private Map<String, Object> jsonUnPack(byte[] bts) {
        Map<String, Object> source = JSON.parseObject(bts);
        String action = (String)source.get(ProtocolConstant.ACTION);
        String message = (String) source.get(ProtocolConstant.MSG);
        if (ProtocolConstant.ACTION_BINARY_MSG.equals(action)) {
            byte[] binaryMessage = Base64.getDecoder().decode(message.getBytes(StandardCharsets.UTF_8));
            source.put(ProtocolConstant.MSG, binaryMessage);
        }
        return source;
    }

    private Map<String, Object> binaryKVUnpack(byte[] bts) {
        Map<String, Object> map = new LinkedHashMap<>();
        if (bts[0] != 'b') {
            throw new IllegalArgumentException("binary protocol not right");
        }
        //unpack skip version check
        byte version = bts[1];
        Input input = new Input(bts, 2);
        BinaryView msg = null;
        String action = null;
        while (input.hasNext()) {
            byte k = input.readByte();
            switch (k) {
                case 'w' :
                    map.put(ProtocolConstant.WSGID, StringExt.readStringWithCachePool(input));
                    break;
                case 'c' :
                    map.put(ProtocolConstant.CONNID, StringExt.readString(input));
                    break;
                case 'u' :
                    map.put(ProtocolConstant.UID, StringExt.readString(input));
                    break;
                case 'a' :
                {
                    String v = StringExt.readStringWithCachePool(input);
                    //针对text和binary msg特殊优化。
                    if ("t".equals(v)) {
                        v = ProtocolConstant.ACTION_TEXT_MSG;
                    } else if ("b".equals(v)) {
                        v =  ProtocolConstant.ACTION_BINARY_MSG;
                    }
                    action = v;
                    map.put(ProtocolConstant.ACTION, action);
                }
                break;
                case 'm' :
                    msg = input.readBinary();
                    break;
                default:
                    input.skipBinary();
                    break;
            }
        }
        if (ProtocolConstant.ACTION_BINARY_MSG.equals(action)) {
            if (msg != null) {
                map.put(ProtocolConstant.MSG, msg.toBytes());
            }
        } else {
            if (msg != null) {
                map.put(ProtocolConstant.MSG, msg.toStringUtf8());
            }
        }
        return map;
    }

}
