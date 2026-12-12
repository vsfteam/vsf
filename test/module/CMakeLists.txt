# VSF Test Framework — Module CMake library
# Uses linker-section suite discovery (VSF_TEST_SUITE_REGISTER) and
# compile-time suite selection via -DVSF_TEST_SELECT="<expr>".

set(VSF_TEST_SELECT "*" CACHE STRING "Compile-time suite filter expression (*, all, none, suite/glob, tag:<t>, !tag:<t>, comma/semicolon separated)")

function(vsf_test_select_matches OUT_VAR SUITE_NAME SUITE_TAGS)
    if(NOT DEFINED VSF_TEST_SELECT OR "${VSF_TEST_SELECT}" STREQUAL "" OR "${VSF_TEST_SELECT}" STREQUAL "*" OR "${VSF_TEST_SELECT}" STREQUAL "all")
        set(${OUT_VAR} TRUE PARENT_SCOPE)
        return()
    endif()
    if("${VSF_TEST_SELECT}" STREQUAL "none")
        set(${OUT_VAR} FALSE PARENT_SCOPE)
        return()
    endif()

    string(REPLACE "," ";" _vsf_tokens "${VSF_TEST_SELECT}")
    string(REPLACE " " ";" _vsf_tokens "${_vsf_tokens}")
    string(REPLACE "," ";" _suite_tag_list "${SUITE_TAGS}")

    set(_pos_count 0)
    set(_pos_matched FALSE)
    set(_neg_matched FALSE)

    foreach(_raw_tok IN LISTS _vsf_tokens)
        string(STRIP "${_raw_tok}" _tok)
        if("${_tok}" STREQUAL "")
            continue()
        endif()

        set(_is_neg FALSE)
        if(_tok MATCHES "^!(.*)$")
            set(_is_neg TRUE)
            set(_tok "${CMAKE_MATCH_1}")
        endif()

        set(_tok_hit FALSE)
        if(_tok MATCHES "^tag:(.*)$")
            set(_tag_pat "${CMAKE_MATCH_1}")
            foreach(_t IN LISTS _suite_tag_list)
                if("${_t}" STREQUAL "${_tag_pat}")
                    set(_tok_hit TRUE)
                    break()
                endif()
            endforeach()
        else()
            if(_tok MATCHES "^suite:(.*)$")
                set(_pat "${CMAKE_MATCH_1}")
            else()
                set(_pat "${_tok}")
            endif()

            if(_pat MATCHES "[*?]")
                string(REPLACE "." "\\." _re "${_pat}")
                string(REPLACE "+" "\\+" _re "${_re}")
                string(REPLACE "*" ".*" _re "${_re}")
                string(REPLACE "?" "." _re "${_re}")
                if("${SUITE_NAME}" MATCHES "^${_re}$")
                    set(_tok_hit TRUE)
                endif()
            else()
                if("${SUITE_NAME}" STREQUAL "${_pat}")
                    set(_tok_hit TRUE)
                else()
                    foreach(_t IN LISTS _suite_tag_list)
                        if("${_t}" STREQUAL "${_pat}")
                            set(_tok_hit TRUE)
                            break()
                        endif()
                    endforeach()
                endif()
            endif()
        endif()

        if(_is_neg)
            if(_tok_hit)
                set(_neg_matched TRUE)
            endif()
        else()
            math(EXPR _pos_count "${_pos_count} + 1")
            if(_tok_hit)
                set(_pos_matched TRUE)
            endif()
        endif()
    endforeach()

    if(_neg_matched)
        set(${OUT_VAR} FALSE PARENT_SCOPE)
    elseif(_pos_count GREATER 0)
        set(${OUT_VAR} ${_pos_matched} PARENT_SCOPE)
    else()
        set(${OUT_VAR} TRUE PARENT_SCOPE)
    endif()
endfunction()

if(COMMAND vsf_add_include_directories)
    vsf_add_include_directories(
        ${CMAKE_CURRENT_LIST_DIR}
    )
endif()

if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    set(_vsf_migrated_suites
        "arch_systimer_freq|hal,arch,l0,systimer|${CMAKE_CURRENT_LIST_DIR}/hal/arch/vsf_test_arch_systimer_freq.c"
        "arch_preempt|hal,arch,eda,kernel|${CMAKE_CURRENT_LIST_DIR}/hal/arch/vsf_test_arch_preempt.c"
        "exti|hal,exti,l0|${CMAKE_CURRENT_LIST_DIR}/hal/driver/exti/vsf_test_exti.c"
        "dma_mem2mem|hal,dma,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/dma/vsf_test_dma_mem2mem.c"
        "dma_mem2mem_irq|hal,dma,irq,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/dma/vsf_test_dma_mem2mem_irq.c"
        "dma_scatter_gather|hal,dma,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/dma/vsf_test_dma_scatter_gather.c"
        "flash_boundary|hal,flash,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/flash/vsf_test_flash_boundary.c"
        "flash_erase_program_read|hal,flash,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/flash/vsf_test_flash_erase_program_read.c"
        "usart_request_tx_irq|hal,usart,irq,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/usart/vsf_test_usart_request_tx_irq.c"
        "usart_tx_fifo_irq|hal,usart,irq,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/usart/vsf_test_usart_tx_fifo_irq.c"
        "spi_loopback|hal,spi,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/spi/vsf_test_spi_loopback.c"
        "spi_master_slave|hal,spi,pair,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/spi/vsf_test_spi_master_slave.c"
        "wdt_basic|hal,wdt,l0|${CMAKE_CURRENT_LIST_DIR}/hal/driver/wdt/vsf_test_wdt_basic.c"
        "rng_basic|hal,rng,l0|${CMAKE_CURRENT_LIST_DIR}/hal/driver/rng/vsf_test_rng_basic.c"
        "rtc_set_get|hal,rtc,l0|${CMAKE_CURRENT_LIST_DIR}/hal/driver/rtc/vsf_test_rtc_set_get.c"
        "rtc_epoch|hal,rtc,l0|${CMAKE_CURRENT_LIST_DIR}/hal/driver/rtc/vsf_test_rtc_epoch.c"
        "timer_oneshot|hal,timer,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/timer/vsf_test_timer_oneshot.c"
        "timer_periodic|hal,timer,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/timer/vsf_test_timer_periodic.c"
        "timer_async|hal,timer,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/timer/vsf_test_timer_async.c"
        "pwm_basic|hal,pwm,l0|${CMAKE_CURRENT_LIST_DIR}/hal/driver/pwm/vsf_test_pwm_basic.c"
        "pwm_dual_channel|hal,pwm,l0|${CMAKE_CURRENT_LIST_DIR}/hal/driver/pwm/vsf_test_pwm_dual_channel.c"
        "adc_oneshot|hal,adc,l0|${CMAKE_CURRENT_LIST_DIR}/hal/driver/adc/vsf_test_adc_oneshot.c"
        "adc_stream|hal,adc,l1|${CMAKE_CURRENT_LIST_DIR}/hal/driver/adc/vsf_test_adc_stream.c"
    )

    foreach(_entry IN LISTS _vsf_migrated_suites)
        string(REPLACE "|" ";" _parts "${_entry}")
        list(GET _parts 0 _s_name)
        list(GET _parts 1 _s_tags)
        list(GET _parts 2 _s_src)
        vsf_test_select_matches(_keep "${_s_name}" "${_s_tags}")
        if(_keep)
            vsf_add_sources(${_s_src})
        endif()
    endforeach()
endif()
