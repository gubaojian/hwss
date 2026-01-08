package com.github.wsg.client.message.domain;

public class CloseMessage extends Message {

    public static final String DEFAULT_CLOSE_REASON = "close ws by wsg-interact";
    private static final long serialVersionUID = 20250810214289333L;
    private String reason;


    public String getReason() {
        if (reason == null) {
            return DEFAULT_CLOSE_REASON;
        }
        return reason;
    }

    public void setReason(String reason) {
        this.reason = reason;
    }
}
