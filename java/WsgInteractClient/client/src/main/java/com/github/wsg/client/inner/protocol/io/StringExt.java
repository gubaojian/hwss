package com.github.wsg.client.inner.protocol.io;

import java.nio.charset.StandardCharsets;

public class StringExt {
    public static void writeString(Output output, String str) {
        byte[] bts = str.getBytes(StandardCharsets.UTF_8);
        output.writeBinary(bts);
    }

    public static void writeStringWithCachePool(Output output, String str) {
        output.writeBinary(SmallStringCache.utf8Bytes(str));
    }


    public static String readString(Input input) {
        return input.readBinary().toStringUtf8();
    }

    public static String readStringWithCachePool(Input input) {
        BinaryView binaryView = input.readBinary();
        return SmallStringCache.stringFromUtf8(binaryView.getBuffer(), binaryView.getPosition(), binaryView.getLength());
    }

}
