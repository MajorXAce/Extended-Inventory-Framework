option casemap:none
EXTERN rlc_pre:PROC,rlc_post:PROC,rlc_abandon_handler:PROC,rlc_mask:QWORD
EXTERN rlc_originals:QWORD
.code
PUBLIC rlc_adapter_0
rlc_adapter_0 PROC
PUBLIC rlc_pc_0
rlc_pc_0 LABEL BYTE
pushfq
PUBLIC rlc_pc_1
rlc_pc_1 LABEL BYTE
sub rsp,0FC0h
PUBLIC rlc_pc_2
rlc_pc_2 LABEL BYTE
mov [rsp+040h],rax
PUBLIC rlc_pc_3
rlc_pc_3 LABEL BYTE
mov [rsp+048h],rcx
PUBLIC rlc_pc_4
rlc_pc_4 LABEL BYTE
mov [rsp+050h],rdx
PUBLIC rlc_pc_5
rlc_pc_5 LABEL BYTE
mov [rsp+058h],rbx
PUBLIC rlc_pc_6
rlc_pc_6 LABEL BYTE
mov [rsp+060h],rbp
PUBLIC rlc_pc_7
rlc_pc_7 LABEL BYTE
mov [rsp+068h],rsi
PUBLIC rlc_pc_8
rlc_pc_8 LABEL BYTE
mov [rsp+070h],rdi
PUBLIC rlc_pc_9
rlc_pc_9 LABEL BYTE
mov [rsp+078h],r8
PUBLIC rlc_pc_10
rlc_pc_10 LABEL BYTE
mov [rsp+080h],r9
PUBLIC rlc_pc_11
rlc_pc_11 LABEL BYTE
mov [rsp+088h],r10
PUBLIC rlc_pc_12
rlc_pc_12 LABEL BYTE
mov [rsp+090h],r11
PUBLIC rlc_pc_13
rlc_pc_13 LABEL BYTE
mov [rsp+098h],r12
PUBLIC rlc_pc_14
rlc_pc_14 LABEL BYTE
mov [rsp+0A0h],r13
PUBLIC rlc_pc_15
rlc_pc_15 LABEL BYTE
mov [rsp+0A8h],r14
PUBLIC rlc_pc_16
rlc_pc_16 LABEL BYTE
mov [rsp+0B0h],r15
PUBLIC rlc_pc_17
rlc_pc_17 LABEL BYTE
fxsave64 [rsp+100h]
PUBLIC rlc_pc_18
rlc_pc_18 LABEL BYTE
mov qword ptr [rsp+0C0h],0
PUBLIC rlc_pc_19
rlc_pc_19 LABEL BYTE
mov qword ptr [rsp+0C8h],0
PUBLIC rlc_pc_20
rlc_pc_20 LABEL BYTE
cld
PUBLIC rlc_pc_21
rlc_pc_21 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_22
rlc_pc_22 LABEL BYTE
je t0_pre_saved
PUBLIC rlc_pc_23
rlc_pc_23 LABEL BYTE
xor ecx,ecx
PUBLIC rlc_pc_24
rlc_pc_24 LABEL BYTE
xgetbv
PUBLIC rlc_pc_25
rlc_pc_25 LABEL BYTE
cmp eax,dword ptr rlc_mask
PUBLIC rlc_pc_26
rlc_pc_26 LABEL BYTE
jne t0_pre_mismatch
PUBLIC rlc_pc_27
rlc_pc_27 LABEL BYTE
cmp edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_28
rlc_pc_28 LABEL BYTE
jne t0_pre_mismatch
PUBLIC rlc_pc_29
rlc_pc_29 LABEL BYTE
lea rdi,[rsp+33Fh]
PUBLIC rlc_pc_30
rlc_pc_30 LABEL BYTE
and rdi,-64
PUBLIC rlc_pc_31
rlc_pc_31 LABEL BYTE
mov r10,rdi
PUBLIC rlc_pc_32
rlc_pc_32 LABEL BYTE
xor eax,eax
PUBLIC rlc_pc_33
rlc_pc_33 LABEL BYTE
mov ecx,384
PUBLIC rlc_pc_34
rlc_pc_34 LABEL BYTE
rep stosq
PUBLIC rlc_pc_35
rlc_pc_35 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_36
rlc_pc_36 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_37
rlc_pc_37 LABEL BYTE
xsave64 [r10]
t0_pre_saved:
PUBLIC rlc_pc_38
rlc_pc_38 LABEL BYTE
fninit
PUBLIC rlc_pc_39
rlc_pc_39 LABEL BYTE
ldmxcsr dword ptr rlc_helper_mxcsr
PUBLIC rlc_pc_40
rlc_pc_40 LABEL BYTE
mov ecx,0
PUBLIC rlc_pc_41
rlc_pc_41 LABEL BYTE
mov rdx,rsp
PUBLIC rlc_pc_42
rlc_pc_42 LABEL BYTE
lea r8,[rsp+0FC8h]
PUBLIC rlc_pc_43
rlc_pc_43 LABEL BYTE
call rlc_pre
PUBLIC rlc_pc_44
rlc_pc_44 LABEL BYTE
mov [rsp+0C0h],rax
PUBLIC rlc_pc_45
rlc_pc_45 LABEL BYTE
mov qword ptr [rsp+0C8h],1
PUBLIC rlc_pc_46
rlc_pc_46 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_47
rlc_pc_47 LABEL BYTE
je t0_pre_legacy
PUBLIC rlc_pc_48
rlc_pc_48 LABEL BYTE
lea r10,[rsp+33Fh]
PUBLIC rlc_pc_49
rlc_pc_49 LABEL BYTE
and r10,-64
PUBLIC rlc_pc_50
rlc_pc_50 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_51
rlc_pc_51 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_52
rlc_pc_52 LABEL BYTE
xrstor64 [r10]
t0_pre_legacy:
PUBLIC rlc_pc_53
rlc_pc_53 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_54
rlc_pc_54 LABEL BYTE
jmp t0_pre_restore
t0_pre_mismatch:
PUBLIC rlc_pc_55
rlc_pc_55 LABEL BYTE
fxrstor64 [rsp+100h]
t0_pre_restore:
PUBLIC rlc_pc_56
rlc_pc_56 LABEL BYTE
mov rax,[rsp+0FD0h]
PUBLIC rlc_pc_57
rlc_pc_57 LABEL BYTE
mov [rsp+00h],rax
PUBLIC rlc_pc_58
rlc_pc_58 LABEL BYTE
mov rax,[rsp+0FD8h]
PUBLIC rlc_pc_59
rlc_pc_59 LABEL BYTE
mov [rsp+08h],rax
PUBLIC rlc_pc_60
rlc_pc_60 LABEL BYTE
mov rax,[rsp+0FE0h]
PUBLIC rlc_pc_61
rlc_pc_61 LABEL BYTE
mov [rsp+010h],rax
PUBLIC rlc_pc_62
rlc_pc_62 LABEL BYTE
mov rax,[rsp+0FE8h]
PUBLIC rlc_pc_63
rlc_pc_63 LABEL BYTE
mov [rsp+018h],rax
PUBLIC rlc_pc_64
rlc_pc_64 LABEL BYTE
mov rax,[rsp+0FF0h]
PUBLIC rlc_pc_65
rlc_pc_65 LABEL BYTE
mov [rsp+20h],rax
PUBLIC rlc_pc_66
rlc_pc_66 LABEL BYTE
cmp qword ptr [rsp+0C0h],0
PUBLIC rlc_pc_67
rlc_pc_67 LABEL BYTE
je t0_refused_tail
PUBLIC rlc_pc_68
rlc_pc_68 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_69
rlc_pc_69 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_70
rlc_pc_70 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_71
rlc_pc_71 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_72
rlc_pc_72 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_73
rlc_pc_73 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_74
rlc_pc_74 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_75
rlc_pc_75 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_76
rlc_pc_76 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_77
rlc_pc_77 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_78
rlc_pc_78 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_79
rlc_pc_79 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_80
rlc_pc_80 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_81
rlc_pc_81 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_82
rlc_pc_82 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_83
rlc_pc_83 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_84
rlc_pc_84 LABEL BYTE
popfq
PUBLIC rlc_pc_85
rlc_pc_85 LABEL BYTE
call qword ptr [rlc_originals+0]
PUBLIC rlc_pc_86
rlc_pc_86 LABEL BYTE
mov [rsp+040h],rax
PUBLIC rlc_pc_87
rlc_pc_87 LABEL BYTE
mov [rsp+048h],rcx
PUBLIC rlc_pc_88
rlc_pc_88 LABEL BYTE
mov [rsp+050h],rdx
PUBLIC rlc_pc_89
rlc_pc_89 LABEL BYTE
mov [rsp+058h],rbx
PUBLIC rlc_pc_90
rlc_pc_90 LABEL BYTE
mov [rsp+060h],rbp
PUBLIC rlc_pc_91
rlc_pc_91 LABEL BYTE
mov [rsp+068h],rsi
PUBLIC rlc_pc_92
rlc_pc_92 LABEL BYTE
mov [rsp+070h],rdi
PUBLIC rlc_pc_93
rlc_pc_93 LABEL BYTE
mov [rsp+078h],r8
PUBLIC rlc_pc_94
rlc_pc_94 LABEL BYTE
mov [rsp+080h],r9
PUBLIC rlc_pc_95
rlc_pc_95 LABEL BYTE
mov [rsp+088h],r10
PUBLIC rlc_pc_96
rlc_pc_96 LABEL BYTE
mov [rsp+090h],r11
PUBLIC rlc_pc_97
rlc_pc_97 LABEL BYTE
mov [rsp+098h],r12
PUBLIC rlc_pc_98
rlc_pc_98 LABEL BYTE
mov [rsp+0A0h],r13
PUBLIC rlc_pc_99
rlc_pc_99 LABEL BYTE
mov [rsp+0A8h],r14
PUBLIC rlc_pc_100
rlc_pc_100 LABEL BYTE
mov [rsp+0B0h],r15
PUBLIC rlc_pc_101
rlc_pc_101 LABEL BYTE
pushfq
PUBLIC rlc_pc_102
rlc_pc_102 LABEL BYTE
pop qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_103
rlc_pc_103 LABEL BYTE
fxsave64 [rsp+100h]
PUBLIC rlc_pc_104
rlc_pc_104 LABEL BYTE
cld
PUBLIC rlc_pc_105
rlc_pc_105 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_106
rlc_pc_106 LABEL BYTE
je t0_post_saved
PUBLIC rlc_pc_107
rlc_pc_107 LABEL BYTE
xor ecx,ecx
PUBLIC rlc_pc_108
rlc_pc_108 LABEL BYTE
xgetbv
PUBLIC rlc_pc_109
rlc_pc_109 LABEL BYTE
cmp eax,dword ptr rlc_mask
PUBLIC rlc_pc_110
rlc_pc_110 LABEL BYTE
jne t0_post_mismatch
PUBLIC rlc_pc_111
rlc_pc_111 LABEL BYTE
cmp edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_112
rlc_pc_112 LABEL BYTE
jne t0_post_mismatch
PUBLIC rlc_pc_113
rlc_pc_113 LABEL BYTE
lea rdi,[rsp+33Fh]
PUBLIC rlc_pc_114
rlc_pc_114 LABEL BYTE
and rdi,-64
PUBLIC rlc_pc_115
rlc_pc_115 LABEL BYTE
mov r10,rdi
PUBLIC rlc_pc_116
rlc_pc_116 LABEL BYTE
xor eax,eax
PUBLIC rlc_pc_117
rlc_pc_117 LABEL BYTE
mov ecx,384
PUBLIC rlc_pc_118
rlc_pc_118 LABEL BYTE
rep stosq
PUBLIC rlc_pc_119
rlc_pc_119 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_120
rlc_pc_120 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_121
rlc_pc_121 LABEL BYTE
xsave64 [r10]
t0_post_saved:
PUBLIC rlc_pc_122
rlc_pc_122 LABEL BYTE
fninit
PUBLIC rlc_pc_123
rlc_pc_123 LABEL BYTE
ldmxcsr dword ptr rlc_helper_mxcsr
PUBLIC rlc_pc_124
rlc_pc_124 LABEL BYTE
mov ecx,0
PUBLIC rlc_pc_125
rlc_pc_125 LABEL BYTE
mov rdx,rsp
PUBLIC rlc_pc_126
rlc_pc_126 LABEL BYTE
mov r8,[rsp+0C0h]
PUBLIC rlc_pc_127
rlc_pc_127 LABEL BYTE
call rlc_post
PUBLIC rlc_pc_128
rlc_pc_128 LABEL BYTE
mov qword ptr [rsp+0C8h],0
PUBLIC rlc_pc_129
rlc_pc_129 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_130
rlc_pc_130 LABEL BYTE
je t0_post_legacy
PUBLIC rlc_pc_131
rlc_pc_131 LABEL BYTE
lea r10,[rsp+33Fh]
PUBLIC rlc_pc_132
rlc_pc_132 LABEL BYTE
and r10,-64
PUBLIC rlc_pc_133
rlc_pc_133 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_134
rlc_pc_134 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_135
rlc_pc_135 LABEL BYTE
xrstor64 [r10]
t0_post_legacy:
PUBLIC rlc_pc_136
rlc_pc_136 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_137
rlc_pc_137 LABEL BYTE
jmp t0_post_restore
t0_post_mismatch:
PUBLIC rlc_pc_138
rlc_pc_138 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_139
rlc_pc_139 LABEL BYTE
mov qword ptr [rsp+0C8h],0
t0_post_restore:
PUBLIC rlc_pc_140
rlc_pc_140 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_141
rlc_pc_141 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_142
rlc_pc_142 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_143
rlc_pc_143 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_144
rlc_pc_144 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_145
rlc_pc_145 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_146
rlc_pc_146 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_147
rlc_pc_147 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_148
rlc_pc_148 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_149
rlc_pc_149 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_150
rlc_pc_150 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_151
rlc_pc_151 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_152
rlc_pc_152 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_153
rlc_pc_153 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_154
rlc_pc_154 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_155
rlc_pc_155 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_156
rlc_pc_156 LABEL BYTE
popfq
PUBLIC rlc_pc_157
rlc_pc_157 LABEL BYTE
lea rsp,[rsp+0FC8h]
PUBLIC rlc_pc_158
rlc_pc_158 LABEL BYTE
ret
t0_refused_tail:
PUBLIC rlc_pc_159
rlc_pc_159 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_160
rlc_pc_160 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_161
rlc_pc_161 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_162
rlc_pc_162 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_163
rlc_pc_163 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_164
rlc_pc_164 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_165
rlc_pc_165 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_166
rlc_pc_166 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_167
rlc_pc_167 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_168
rlc_pc_168 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_169
rlc_pc_169 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_170
rlc_pc_170 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_171
rlc_pc_171 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_172
rlc_pc_172 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_173
rlc_pc_173 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_174
rlc_pc_174 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_175
rlc_pc_175 LABEL BYTE
popfq
PUBLIC rlc_pc_176
rlc_pc_176 LABEL BYTE
lea rsp,[rsp+0FC8h]
PUBLIC rlc_pc_177
rlc_pc_177 LABEL BYTE
jmp qword ptr [rlc_originals+0]
rlc_adapter_0 ENDP
PUBLIC rlc_adapter_1
rlc_adapter_1 PROC
PUBLIC rlc_pc_178
rlc_pc_178 LABEL BYTE
pushfq
PUBLIC rlc_pc_179
rlc_pc_179 LABEL BYTE
sub rsp,0FC0h
PUBLIC rlc_pc_180
rlc_pc_180 LABEL BYTE
mov [rsp+040h],rax
PUBLIC rlc_pc_181
rlc_pc_181 LABEL BYTE
mov [rsp+048h],rcx
PUBLIC rlc_pc_182
rlc_pc_182 LABEL BYTE
mov [rsp+050h],rdx
PUBLIC rlc_pc_183
rlc_pc_183 LABEL BYTE
mov [rsp+058h],rbx
PUBLIC rlc_pc_184
rlc_pc_184 LABEL BYTE
mov [rsp+060h],rbp
PUBLIC rlc_pc_185
rlc_pc_185 LABEL BYTE
mov [rsp+068h],rsi
PUBLIC rlc_pc_186
rlc_pc_186 LABEL BYTE
mov [rsp+070h],rdi
PUBLIC rlc_pc_187
rlc_pc_187 LABEL BYTE
mov [rsp+078h],r8
PUBLIC rlc_pc_188
rlc_pc_188 LABEL BYTE
mov [rsp+080h],r9
PUBLIC rlc_pc_189
rlc_pc_189 LABEL BYTE
mov [rsp+088h],r10
PUBLIC rlc_pc_190
rlc_pc_190 LABEL BYTE
mov [rsp+090h],r11
PUBLIC rlc_pc_191
rlc_pc_191 LABEL BYTE
mov [rsp+098h],r12
PUBLIC rlc_pc_192
rlc_pc_192 LABEL BYTE
mov [rsp+0A0h],r13
PUBLIC rlc_pc_193
rlc_pc_193 LABEL BYTE
mov [rsp+0A8h],r14
PUBLIC rlc_pc_194
rlc_pc_194 LABEL BYTE
mov [rsp+0B0h],r15
PUBLIC rlc_pc_195
rlc_pc_195 LABEL BYTE
fxsave64 [rsp+100h]
PUBLIC rlc_pc_196
rlc_pc_196 LABEL BYTE
mov qword ptr [rsp+0C0h],0
PUBLIC rlc_pc_197
rlc_pc_197 LABEL BYTE
mov qword ptr [rsp+0C8h],0
PUBLIC rlc_pc_198
rlc_pc_198 LABEL BYTE
cld
PUBLIC rlc_pc_199
rlc_pc_199 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_200
rlc_pc_200 LABEL BYTE
je t1_pre_saved
PUBLIC rlc_pc_201
rlc_pc_201 LABEL BYTE
xor ecx,ecx
PUBLIC rlc_pc_202
rlc_pc_202 LABEL BYTE
xgetbv
PUBLIC rlc_pc_203
rlc_pc_203 LABEL BYTE
cmp eax,dword ptr rlc_mask
PUBLIC rlc_pc_204
rlc_pc_204 LABEL BYTE
jne t1_pre_mismatch
PUBLIC rlc_pc_205
rlc_pc_205 LABEL BYTE
cmp edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_206
rlc_pc_206 LABEL BYTE
jne t1_pre_mismatch
PUBLIC rlc_pc_207
rlc_pc_207 LABEL BYTE
lea rdi,[rsp+33Fh]
PUBLIC rlc_pc_208
rlc_pc_208 LABEL BYTE
and rdi,-64
PUBLIC rlc_pc_209
rlc_pc_209 LABEL BYTE
mov r10,rdi
PUBLIC rlc_pc_210
rlc_pc_210 LABEL BYTE
xor eax,eax
PUBLIC rlc_pc_211
rlc_pc_211 LABEL BYTE
mov ecx,384
PUBLIC rlc_pc_212
rlc_pc_212 LABEL BYTE
rep stosq
PUBLIC rlc_pc_213
rlc_pc_213 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_214
rlc_pc_214 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_215
rlc_pc_215 LABEL BYTE
xsave64 [r10]
t1_pre_saved:
PUBLIC rlc_pc_216
rlc_pc_216 LABEL BYTE
fninit
PUBLIC rlc_pc_217
rlc_pc_217 LABEL BYTE
ldmxcsr dword ptr rlc_helper_mxcsr
PUBLIC rlc_pc_218
rlc_pc_218 LABEL BYTE
mov ecx,1
PUBLIC rlc_pc_219
rlc_pc_219 LABEL BYTE
mov rdx,rsp
PUBLIC rlc_pc_220
rlc_pc_220 LABEL BYTE
lea r8,[rsp+0FC8h]
PUBLIC rlc_pc_221
rlc_pc_221 LABEL BYTE
call rlc_pre
PUBLIC rlc_pc_222
rlc_pc_222 LABEL BYTE
mov [rsp+0C0h],rax
PUBLIC rlc_pc_223
rlc_pc_223 LABEL BYTE
mov qword ptr [rsp+0C8h],1
PUBLIC rlc_pc_224
rlc_pc_224 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_225
rlc_pc_225 LABEL BYTE
je t1_pre_legacy
PUBLIC rlc_pc_226
rlc_pc_226 LABEL BYTE
lea r10,[rsp+33Fh]
PUBLIC rlc_pc_227
rlc_pc_227 LABEL BYTE
and r10,-64
PUBLIC rlc_pc_228
rlc_pc_228 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_229
rlc_pc_229 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_230
rlc_pc_230 LABEL BYTE
xrstor64 [r10]
t1_pre_legacy:
PUBLIC rlc_pc_231
rlc_pc_231 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_232
rlc_pc_232 LABEL BYTE
jmp t1_pre_restore
t1_pre_mismatch:
PUBLIC rlc_pc_233
rlc_pc_233 LABEL BYTE
fxrstor64 [rsp+100h]
t1_pre_restore:
PUBLIC rlc_pc_234
rlc_pc_234 LABEL BYTE
mov rax,[rsp+0FD0h]
PUBLIC rlc_pc_235
rlc_pc_235 LABEL BYTE
mov [rsp+00h],rax
PUBLIC rlc_pc_236
rlc_pc_236 LABEL BYTE
mov rax,[rsp+0FD8h]
PUBLIC rlc_pc_237
rlc_pc_237 LABEL BYTE
mov [rsp+08h],rax
PUBLIC rlc_pc_238
rlc_pc_238 LABEL BYTE
mov rax,[rsp+0FE0h]
PUBLIC rlc_pc_239
rlc_pc_239 LABEL BYTE
mov [rsp+010h],rax
PUBLIC rlc_pc_240
rlc_pc_240 LABEL BYTE
mov rax,[rsp+0FE8h]
PUBLIC rlc_pc_241
rlc_pc_241 LABEL BYTE
mov [rsp+018h],rax
PUBLIC rlc_pc_242
rlc_pc_242 LABEL BYTE
cmp qword ptr [rsp+0C0h],0
PUBLIC rlc_pc_243
rlc_pc_243 LABEL BYTE
je t1_refused_tail
PUBLIC rlc_pc_244
rlc_pc_244 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_245
rlc_pc_245 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_246
rlc_pc_246 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_247
rlc_pc_247 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_248
rlc_pc_248 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_249
rlc_pc_249 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_250
rlc_pc_250 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_251
rlc_pc_251 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_252
rlc_pc_252 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_253
rlc_pc_253 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_254
rlc_pc_254 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_255
rlc_pc_255 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_256
rlc_pc_256 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_257
rlc_pc_257 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_258
rlc_pc_258 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_259
rlc_pc_259 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_260
rlc_pc_260 LABEL BYTE
popfq
PUBLIC rlc_pc_261
rlc_pc_261 LABEL BYTE
call qword ptr [rlc_originals+8]
PUBLIC rlc_pc_262
rlc_pc_262 LABEL BYTE
mov [rsp+040h],rax
PUBLIC rlc_pc_263
rlc_pc_263 LABEL BYTE
mov [rsp+048h],rcx
PUBLIC rlc_pc_264
rlc_pc_264 LABEL BYTE
mov [rsp+050h],rdx
PUBLIC rlc_pc_265
rlc_pc_265 LABEL BYTE
mov [rsp+058h],rbx
PUBLIC rlc_pc_266
rlc_pc_266 LABEL BYTE
mov [rsp+060h],rbp
PUBLIC rlc_pc_267
rlc_pc_267 LABEL BYTE
mov [rsp+068h],rsi
PUBLIC rlc_pc_268
rlc_pc_268 LABEL BYTE
mov [rsp+070h],rdi
PUBLIC rlc_pc_269
rlc_pc_269 LABEL BYTE
mov [rsp+078h],r8
PUBLIC rlc_pc_270
rlc_pc_270 LABEL BYTE
mov [rsp+080h],r9
PUBLIC rlc_pc_271
rlc_pc_271 LABEL BYTE
mov [rsp+088h],r10
PUBLIC rlc_pc_272
rlc_pc_272 LABEL BYTE
mov [rsp+090h],r11
PUBLIC rlc_pc_273
rlc_pc_273 LABEL BYTE
mov [rsp+098h],r12
PUBLIC rlc_pc_274
rlc_pc_274 LABEL BYTE
mov [rsp+0A0h],r13
PUBLIC rlc_pc_275
rlc_pc_275 LABEL BYTE
mov [rsp+0A8h],r14
PUBLIC rlc_pc_276
rlc_pc_276 LABEL BYTE
mov [rsp+0B0h],r15
PUBLIC rlc_pc_277
rlc_pc_277 LABEL BYTE
pushfq
PUBLIC rlc_pc_278
rlc_pc_278 LABEL BYTE
pop qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_279
rlc_pc_279 LABEL BYTE
fxsave64 [rsp+100h]
PUBLIC rlc_pc_280
rlc_pc_280 LABEL BYTE
cld
PUBLIC rlc_pc_281
rlc_pc_281 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_282
rlc_pc_282 LABEL BYTE
je t1_post_saved
PUBLIC rlc_pc_283
rlc_pc_283 LABEL BYTE
xor ecx,ecx
PUBLIC rlc_pc_284
rlc_pc_284 LABEL BYTE
xgetbv
PUBLIC rlc_pc_285
rlc_pc_285 LABEL BYTE
cmp eax,dword ptr rlc_mask
PUBLIC rlc_pc_286
rlc_pc_286 LABEL BYTE
jne t1_post_mismatch
PUBLIC rlc_pc_287
rlc_pc_287 LABEL BYTE
cmp edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_288
rlc_pc_288 LABEL BYTE
jne t1_post_mismatch
PUBLIC rlc_pc_289
rlc_pc_289 LABEL BYTE
lea rdi,[rsp+33Fh]
PUBLIC rlc_pc_290
rlc_pc_290 LABEL BYTE
and rdi,-64
PUBLIC rlc_pc_291
rlc_pc_291 LABEL BYTE
mov r10,rdi
PUBLIC rlc_pc_292
rlc_pc_292 LABEL BYTE
xor eax,eax
PUBLIC rlc_pc_293
rlc_pc_293 LABEL BYTE
mov ecx,384
PUBLIC rlc_pc_294
rlc_pc_294 LABEL BYTE
rep stosq
PUBLIC rlc_pc_295
rlc_pc_295 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_296
rlc_pc_296 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_297
rlc_pc_297 LABEL BYTE
xsave64 [r10]
t1_post_saved:
PUBLIC rlc_pc_298
rlc_pc_298 LABEL BYTE
fninit
PUBLIC rlc_pc_299
rlc_pc_299 LABEL BYTE
ldmxcsr dword ptr rlc_helper_mxcsr
PUBLIC rlc_pc_300
rlc_pc_300 LABEL BYTE
mov ecx,1
PUBLIC rlc_pc_301
rlc_pc_301 LABEL BYTE
mov rdx,rsp
PUBLIC rlc_pc_302
rlc_pc_302 LABEL BYTE
mov r8,[rsp+0C0h]
PUBLIC rlc_pc_303
rlc_pc_303 LABEL BYTE
call rlc_post
PUBLIC rlc_pc_304
rlc_pc_304 LABEL BYTE
mov qword ptr [rsp+0C8h],0
PUBLIC rlc_pc_305
rlc_pc_305 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_306
rlc_pc_306 LABEL BYTE
je t1_post_legacy
PUBLIC rlc_pc_307
rlc_pc_307 LABEL BYTE
lea r10,[rsp+33Fh]
PUBLIC rlc_pc_308
rlc_pc_308 LABEL BYTE
and r10,-64
PUBLIC rlc_pc_309
rlc_pc_309 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_310
rlc_pc_310 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_311
rlc_pc_311 LABEL BYTE
xrstor64 [r10]
t1_post_legacy:
PUBLIC rlc_pc_312
rlc_pc_312 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_313
rlc_pc_313 LABEL BYTE
jmp t1_post_restore
t1_post_mismatch:
PUBLIC rlc_pc_314
rlc_pc_314 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_315
rlc_pc_315 LABEL BYTE
mov qword ptr [rsp+0C8h],0
t1_post_restore:
PUBLIC rlc_pc_316
rlc_pc_316 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_317
rlc_pc_317 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_318
rlc_pc_318 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_319
rlc_pc_319 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_320
rlc_pc_320 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_321
rlc_pc_321 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_322
rlc_pc_322 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_323
rlc_pc_323 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_324
rlc_pc_324 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_325
rlc_pc_325 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_326
rlc_pc_326 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_327
rlc_pc_327 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_328
rlc_pc_328 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_329
rlc_pc_329 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_330
rlc_pc_330 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_331
rlc_pc_331 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_332
rlc_pc_332 LABEL BYTE
popfq
PUBLIC rlc_pc_333
rlc_pc_333 LABEL BYTE
lea rsp,[rsp+0FC8h]
PUBLIC rlc_pc_334
rlc_pc_334 LABEL BYTE
ret
t1_refused_tail:
PUBLIC rlc_pc_335
rlc_pc_335 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_336
rlc_pc_336 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_337
rlc_pc_337 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_338
rlc_pc_338 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_339
rlc_pc_339 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_340
rlc_pc_340 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_341
rlc_pc_341 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_342
rlc_pc_342 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_343
rlc_pc_343 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_344
rlc_pc_344 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_345
rlc_pc_345 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_346
rlc_pc_346 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_347
rlc_pc_347 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_348
rlc_pc_348 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_349
rlc_pc_349 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_350
rlc_pc_350 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_351
rlc_pc_351 LABEL BYTE
popfq
PUBLIC rlc_pc_352
rlc_pc_352 LABEL BYTE
lea rsp,[rsp+0FC8h]
PUBLIC rlc_pc_353
rlc_pc_353 LABEL BYTE
jmp qword ptr [rlc_originals+8]
rlc_adapter_1 ENDP
PUBLIC rlc_adapter_2
rlc_adapter_2 PROC
PUBLIC rlc_pc_354
rlc_pc_354 LABEL BYTE
pushfq
PUBLIC rlc_pc_355
rlc_pc_355 LABEL BYTE
sub rsp,0FC0h
PUBLIC rlc_pc_356
rlc_pc_356 LABEL BYTE
mov [rsp+040h],rax
PUBLIC rlc_pc_357
rlc_pc_357 LABEL BYTE
mov [rsp+048h],rcx
PUBLIC rlc_pc_358
rlc_pc_358 LABEL BYTE
mov [rsp+050h],rdx
PUBLIC rlc_pc_359
rlc_pc_359 LABEL BYTE
mov [rsp+058h],rbx
PUBLIC rlc_pc_360
rlc_pc_360 LABEL BYTE
mov [rsp+060h],rbp
PUBLIC rlc_pc_361
rlc_pc_361 LABEL BYTE
mov [rsp+068h],rsi
PUBLIC rlc_pc_362
rlc_pc_362 LABEL BYTE
mov [rsp+070h],rdi
PUBLIC rlc_pc_363
rlc_pc_363 LABEL BYTE
mov [rsp+078h],r8
PUBLIC rlc_pc_364
rlc_pc_364 LABEL BYTE
mov [rsp+080h],r9
PUBLIC rlc_pc_365
rlc_pc_365 LABEL BYTE
mov [rsp+088h],r10
PUBLIC rlc_pc_366
rlc_pc_366 LABEL BYTE
mov [rsp+090h],r11
PUBLIC rlc_pc_367
rlc_pc_367 LABEL BYTE
mov [rsp+098h],r12
PUBLIC rlc_pc_368
rlc_pc_368 LABEL BYTE
mov [rsp+0A0h],r13
PUBLIC rlc_pc_369
rlc_pc_369 LABEL BYTE
mov [rsp+0A8h],r14
PUBLIC rlc_pc_370
rlc_pc_370 LABEL BYTE
mov [rsp+0B0h],r15
PUBLIC rlc_pc_371
rlc_pc_371 LABEL BYTE
fxsave64 [rsp+100h]
PUBLIC rlc_pc_372
rlc_pc_372 LABEL BYTE
mov qword ptr [rsp+0C0h],0
PUBLIC rlc_pc_373
rlc_pc_373 LABEL BYTE
mov qword ptr [rsp+0C8h],0
PUBLIC rlc_pc_374
rlc_pc_374 LABEL BYTE
cld
PUBLIC rlc_pc_375
rlc_pc_375 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_376
rlc_pc_376 LABEL BYTE
je t2_pre_saved
PUBLIC rlc_pc_377
rlc_pc_377 LABEL BYTE
xor ecx,ecx
PUBLIC rlc_pc_378
rlc_pc_378 LABEL BYTE
xgetbv
PUBLIC rlc_pc_379
rlc_pc_379 LABEL BYTE
cmp eax,dword ptr rlc_mask
PUBLIC rlc_pc_380
rlc_pc_380 LABEL BYTE
jne t2_pre_mismatch
PUBLIC rlc_pc_381
rlc_pc_381 LABEL BYTE
cmp edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_382
rlc_pc_382 LABEL BYTE
jne t2_pre_mismatch
PUBLIC rlc_pc_383
rlc_pc_383 LABEL BYTE
lea rdi,[rsp+33Fh]
PUBLIC rlc_pc_384
rlc_pc_384 LABEL BYTE
and rdi,-64
PUBLIC rlc_pc_385
rlc_pc_385 LABEL BYTE
mov r10,rdi
PUBLIC rlc_pc_386
rlc_pc_386 LABEL BYTE
xor eax,eax
PUBLIC rlc_pc_387
rlc_pc_387 LABEL BYTE
mov ecx,384
PUBLIC rlc_pc_388
rlc_pc_388 LABEL BYTE
rep stosq
PUBLIC rlc_pc_389
rlc_pc_389 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_390
rlc_pc_390 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_391
rlc_pc_391 LABEL BYTE
xsave64 [r10]
t2_pre_saved:
PUBLIC rlc_pc_392
rlc_pc_392 LABEL BYTE
fninit
PUBLIC rlc_pc_393
rlc_pc_393 LABEL BYTE
ldmxcsr dword ptr rlc_helper_mxcsr
PUBLIC rlc_pc_394
rlc_pc_394 LABEL BYTE
mov ecx,2
PUBLIC rlc_pc_395
rlc_pc_395 LABEL BYTE
mov rdx,rsp
PUBLIC rlc_pc_396
rlc_pc_396 LABEL BYTE
lea r8,[rsp+0FC8h]
PUBLIC rlc_pc_397
rlc_pc_397 LABEL BYTE
call rlc_pre
PUBLIC rlc_pc_398
rlc_pc_398 LABEL BYTE
mov [rsp+0C0h],rax
PUBLIC rlc_pc_399
rlc_pc_399 LABEL BYTE
mov qword ptr [rsp+0C8h],1
PUBLIC rlc_pc_400
rlc_pc_400 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_401
rlc_pc_401 LABEL BYTE
je t2_pre_legacy
PUBLIC rlc_pc_402
rlc_pc_402 LABEL BYTE
lea r10,[rsp+33Fh]
PUBLIC rlc_pc_403
rlc_pc_403 LABEL BYTE
and r10,-64
PUBLIC rlc_pc_404
rlc_pc_404 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_405
rlc_pc_405 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_406
rlc_pc_406 LABEL BYTE
xrstor64 [r10]
t2_pre_legacy:
PUBLIC rlc_pc_407
rlc_pc_407 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_408
rlc_pc_408 LABEL BYTE
jmp t2_pre_restore
t2_pre_mismatch:
PUBLIC rlc_pc_409
rlc_pc_409 LABEL BYTE
fxrstor64 [rsp+100h]
t2_pre_restore:
PUBLIC rlc_pc_410
rlc_pc_410 LABEL BYTE
mov rax,[rsp+0FD0h]
PUBLIC rlc_pc_411
rlc_pc_411 LABEL BYTE
mov [rsp+00h],rax
PUBLIC rlc_pc_412
rlc_pc_412 LABEL BYTE
mov rax,[rsp+0FD8h]
PUBLIC rlc_pc_413
rlc_pc_413 LABEL BYTE
mov [rsp+08h],rax
PUBLIC rlc_pc_414
rlc_pc_414 LABEL BYTE
mov rax,[rsp+0FE0h]
PUBLIC rlc_pc_415
rlc_pc_415 LABEL BYTE
mov [rsp+010h],rax
PUBLIC rlc_pc_416
rlc_pc_416 LABEL BYTE
mov rax,[rsp+0FE8h]
PUBLIC rlc_pc_417
rlc_pc_417 LABEL BYTE
mov [rsp+018h],rax
PUBLIC rlc_pc_418
rlc_pc_418 LABEL BYTE
cmp qword ptr [rsp+0C0h],0
PUBLIC rlc_pc_419
rlc_pc_419 LABEL BYTE
je t2_refused_tail
PUBLIC rlc_pc_420
rlc_pc_420 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_421
rlc_pc_421 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_422
rlc_pc_422 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_423
rlc_pc_423 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_424
rlc_pc_424 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_425
rlc_pc_425 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_426
rlc_pc_426 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_427
rlc_pc_427 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_428
rlc_pc_428 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_429
rlc_pc_429 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_430
rlc_pc_430 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_431
rlc_pc_431 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_432
rlc_pc_432 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_433
rlc_pc_433 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_434
rlc_pc_434 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_435
rlc_pc_435 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_436
rlc_pc_436 LABEL BYTE
popfq
PUBLIC rlc_pc_437
rlc_pc_437 LABEL BYTE
call qword ptr [rlc_originals+16]
PUBLIC rlc_pc_438
rlc_pc_438 LABEL BYTE
mov [rsp+040h],rax
PUBLIC rlc_pc_439
rlc_pc_439 LABEL BYTE
mov [rsp+048h],rcx
PUBLIC rlc_pc_440
rlc_pc_440 LABEL BYTE
mov [rsp+050h],rdx
PUBLIC rlc_pc_441
rlc_pc_441 LABEL BYTE
mov [rsp+058h],rbx
PUBLIC rlc_pc_442
rlc_pc_442 LABEL BYTE
mov [rsp+060h],rbp
PUBLIC rlc_pc_443
rlc_pc_443 LABEL BYTE
mov [rsp+068h],rsi
PUBLIC rlc_pc_444
rlc_pc_444 LABEL BYTE
mov [rsp+070h],rdi
PUBLIC rlc_pc_445
rlc_pc_445 LABEL BYTE
mov [rsp+078h],r8
PUBLIC rlc_pc_446
rlc_pc_446 LABEL BYTE
mov [rsp+080h],r9
PUBLIC rlc_pc_447
rlc_pc_447 LABEL BYTE
mov [rsp+088h],r10
PUBLIC rlc_pc_448
rlc_pc_448 LABEL BYTE
mov [rsp+090h],r11
PUBLIC rlc_pc_449
rlc_pc_449 LABEL BYTE
mov [rsp+098h],r12
PUBLIC rlc_pc_450
rlc_pc_450 LABEL BYTE
mov [rsp+0A0h],r13
PUBLIC rlc_pc_451
rlc_pc_451 LABEL BYTE
mov [rsp+0A8h],r14
PUBLIC rlc_pc_452
rlc_pc_452 LABEL BYTE
mov [rsp+0B0h],r15
PUBLIC rlc_pc_453
rlc_pc_453 LABEL BYTE
pushfq
PUBLIC rlc_pc_454
rlc_pc_454 LABEL BYTE
pop qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_455
rlc_pc_455 LABEL BYTE
fxsave64 [rsp+100h]
PUBLIC rlc_pc_456
rlc_pc_456 LABEL BYTE
cld
PUBLIC rlc_pc_457
rlc_pc_457 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_458
rlc_pc_458 LABEL BYTE
je t2_post_saved
PUBLIC rlc_pc_459
rlc_pc_459 LABEL BYTE
xor ecx,ecx
PUBLIC rlc_pc_460
rlc_pc_460 LABEL BYTE
xgetbv
PUBLIC rlc_pc_461
rlc_pc_461 LABEL BYTE
cmp eax,dword ptr rlc_mask
PUBLIC rlc_pc_462
rlc_pc_462 LABEL BYTE
jne t2_post_mismatch
PUBLIC rlc_pc_463
rlc_pc_463 LABEL BYTE
cmp edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_464
rlc_pc_464 LABEL BYTE
jne t2_post_mismatch
PUBLIC rlc_pc_465
rlc_pc_465 LABEL BYTE
lea rdi,[rsp+33Fh]
PUBLIC rlc_pc_466
rlc_pc_466 LABEL BYTE
and rdi,-64
PUBLIC rlc_pc_467
rlc_pc_467 LABEL BYTE
mov r10,rdi
PUBLIC rlc_pc_468
rlc_pc_468 LABEL BYTE
xor eax,eax
PUBLIC rlc_pc_469
rlc_pc_469 LABEL BYTE
mov ecx,384
PUBLIC rlc_pc_470
rlc_pc_470 LABEL BYTE
rep stosq
PUBLIC rlc_pc_471
rlc_pc_471 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_472
rlc_pc_472 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_473
rlc_pc_473 LABEL BYTE
xsave64 [r10]
t2_post_saved:
PUBLIC rlc_pc_474
rlc_pc_474 LABEL BYTE
fninit
PUBLIC rlc_pc_475
rlc_pc_475 LABEL BYTE
ldmxcsr dword ptr rlc_helper_mxcsr
PUBLIC rlc_pc_476
rlc_pc_476 LABEL BYTE
mov ecx,2
PUBLIC rlc_pc_477
rlc_pc_477 LABEL BYTE
mov rdx,rsp
PUBLIC rlc_pc_478
rlc_pc_478 LABEL BYTE
mov r8,[rsp+0C0h]
PUBLIC rlc_pc_479
rlc_pc_479 LABEL BYTE
call rlc_post
PUBLIC rlc_pc_480
rlc_pc_480 LABEL BYTE
mov qword ptr [rsp+0C8h],0
PUBLIC rlc_pc_481
rlc_pc_481 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_482
rlc_pc_482 LABEL BYTE
je t2_post_legacy
PUBLIC rlc_pc_483
rlc_pc_483 LABEL BYTE
lea r10,[rsp+33Fh]
PUBLIC rlc_pc_484
rlc_pc_484 LABEL BYTE
and r10,-64
PUBLIC rlc_pc_485
rlc_pc_485 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_486
rlc_pc_486 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_487
rlc_pc_487 LABEL BYTE
xrstor64 [r10]
t2_post_legacy:
PUBLIC rlc_pc_488
rlc_pc_488 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_489
rlc_pc_489 LABEL BYTE
jmp t2_post_restore
t2_post_mismatch:
PUBLIC rlc_pc_490
rlc_pc_490 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_491
rlc_pc_491 LABEL BYTE
mov qword ptr [rsp+0C8h],0
t2_post_restore:
PUBLIC rlc_pc_492
rlc_pc_492 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_493
rlc_pc_493 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_494
rlc_pc_494 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_495
rlc_pc_495 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_496
rlc_pc_496 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_497
rlc_pc_497 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_498
rlc_pc_498 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_499
rlc_pc_499 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_500
rlc_pc_500 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_501
rlc_pc_501 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_502
rlc_pc_502 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_503
rlc_pc_503 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_504
rlc_pc_504 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_505
rlc_pc_505 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_506
rlc_pc_506 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_507
rlc_pc_507 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_508
rlc_pc_508 LABEL BYTE
popfq
PUBLIC rlc_pc_509
rlc_pc_509 LABEL BYTE
lea rsp,[rsp+0FC8h]
PUBLIC rlc_pc_510
rlc_pc_510 LABEL BYTE
ret
t2_refused_tail:
PUBLIC rlc_pc_511
rlc_pc_511 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_512
rlc_pc_512 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_513
rlc_pc_513 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_514
rlc_pc_514 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_515
rlc_pc_515 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_516
rlc_pc_516 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_517
rlc_pc_517 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_518
rlc_pc_518 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_519
rlc_pc_519 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_520
rlc_pc_520 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_521
rlc_pc_521 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_522
rlc_pc_522 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_523
rlc_pc_523 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_524
rlc_pc_524 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_525
rlc_pc_525 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_526
rlc_pc_526 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_527
rlc_pc_527 LABEL BYTE
popfq
PUBLIC rlc_pc_528
rlc_pc_528 LABEL BYTE
lea rsp,[rsp+0FC8h]
PUBLIC rlc_pc_529
rlc_pc_529 LABEL BYTE
jmp qword ptr [rlc_originals+16]
rlc_adapter_2 ENDP
PUBLIC rlc_adapter_3
rlc_adapter_3 PROC
PUBLIC rlc_pc_530
rlc_pc_530 LABEL BYTE
pushfq
PUBLIC rlc_pc_531
rlc_pc_531 LABEL BYTE
sub rsp,0FC0h
PUBLIC rlc_pc_532
rlc_pc_532 LABEL BYTE
mov [rsp+040h],rax
PUBLIC rlc_pc_533
rlc_pc_533 LABEL BYTE
mov [rsp+048h],rcx
PUBLIC rlc_pc_534
rlc_pc_534 LABEL BYTE
mov [rsp+050h],rdx
PUBLIC rlc_pc_535
rlc_pc_535 LABEL BYTE
mov [rsp+058h],rbx
PUBLIC rlc_pc_536
rlc_pc_536 LABEL BYTE
mov [rsp+060h],rbp
PUBLIC rlc_pc_537
rlc_pc_537 LABEL BYTE
mov [rsp+068h],rsi
PUBLIC rlc_pc_538
rlc_pc_538 LABEL BYTE
mov [rsp+070h],rdi
PUBLIC rlc_pc_539
rlc_pc_539 LABEL BYTE
mov [rsp+078h],r8
PUBLIC rlc_pc_540
rlc_pc_540 LABEL BYTE
mov [rsp+080h],r9
PUBLIC rlc_pc_541
rlc_pc_541 LABEL BYTE
mov [rsp+088h],r10
PUBLIC rlc_pc_542
rlc_pc_542 LABEL BYTE
mov [rsp+090h],r11
PUBLIC rlc_pc_543
rlc_pc_543 LABEL BYTE
mov [rsp+098h],r12
PUBLIC rlc_pc_544
rlc_pc_544 LABEL BYTE
mov [rsp+0A0h],r13
PUBLIC rlc_pc_545
rlc_pc_545 LABEL BYTE
mov [rsp+0A8h],r14
PUBLIC rlc_pc_546
rlc_pc_546 LABEL BYTE
mov [rsp+0B0h],r15
PUBLIC rlc_pc_547
rlc_pc_547 LABEL BYTE
fxsave64 [rsp+100h]
PUBLIC rlc_pc_548
rlc_pc_548 LABEL BYTE
mov qword ptr [rsp+0C0h],0
PUBLIC rlc_pc_549
rlc_pc_549 LABEL BYTE
mov qword ptr [rsp+0C8h],0
PUBLIC rlc_pc_550
rlc_pc_550 LABEL BYTE
cld
PUBLIC rlc_pc_551
rlc_pc_551 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_552
rlc_pc_552 LABEL BYTE
je t3_pre_saved
PUBLIC rlc_pc_553
rlc_pc_553 LABEL BYTE
xor ecx,ecx
PUBLIC rlc_pc_554
rlc_pc_554 LABEL BYTE
xgetbv
PUBLIC rlc_pc_555
rlc_pc_555 LABEL BYTE
cmp eax,dword ptr rlc_mask
PUBLIC rlc_pc_556
rlc_pc_556 LABEL BYTE
jne t3_pre_mismatch
PUBLIC rlc_pc_557
rlc_pc_557 LABEL BYTE
cmp edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_558
rlc_pc_558 LABEL BYTE
jne t3_pre_mismatch
PUBLIC rlc_pc_559
rlc_pc_559 LABEL BYTE
lea rdi,[rsp+33Fh]
PUBLIC rlc_pc_560
rlc_pc_560 LABEL BYTE
and rdi,-64
PUBLIC rlc_pc_561
rlc_pc_561 LABEL BYTE
mov r10,rdi
PUBLIC rlc_pc_562
rlc_pc_562 LABEL BYTE
xor eax,eax
PUBLIC rlc_pc_563
rlc_pc_563 LABEL BYTE
mov ecx,384
PUBLIC rlc_pc_564
rlc_pc_564 LABEL BYTE
rep stosq
PUBLIC rlc_pc_565
rlc_pc_565 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_566
rlc_pc_566 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_567
rlc_pc_567 LABEL BYTE
xsave64 [r10]
t3_pre_saved:
PUBLIC rlc_pc_568
rlc_pc_568 LABEL BYTE
fninit
PUBLIC rlc_pc_569
rlc_pc_569 LABEL BYTE
ldmxcsr dword ptr rlc_helper_mxcsr
PUBLIC rlc_pc_570
rlc_pc_570 LABEL BYTE
mov ecx,3
PUBLIC rlc_pc_571
rlc_pc_571 LABEL BYTE
mov rdx,rsp
PUBLIC rlc_pc_572
rlc_pc_572 LABEL BYTE
lea r8,[rsp+0FC8h]
PUBLIC rlc_pc_573
rlc_pc_573 LABEL BYTE
call rlc_pre
PUBLIC rlc_pc_574
rlc_pc_574 LABEL BYTE
mov [rsp+0C0h],rax
PUBLIC rlc_pc_575
rlc_pc_575 LABEL BYTE
mov qword ptr [rsp+0C8h],1
PUBLIC rlc_pc_576
rlc_pc_576 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_577
rlc_pc_577 LABEL BYTE
je t3_pre_legacy
PUBLIC rlc_pc_578
rlc_pc_578 LABEL BYTE
lea r10,[rsp+33Fh]
PUBLIC rlc_pc_579
rlc_pc_579 LABEL BYTE
and r10,-64
PUBLIC rlc_pc_580
rlc_pc_580 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_581
rlc_pc_581 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_582
rlc_pc_582 LABEL BYTE
xrstor64 [r10]
t3_pre_legacy:
PUBLIC rlc_pc_583
rlc_pc_583 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_584
rlc_pc_584 LABEL BYTE
jmp t3_pre_restore
t3_pre_mismatch:
PUBLIC rlc_pc_585
rlc_pc_585 LABEL BYTE
fxrstor64 [rsp+100h]
t3_pre_restore:
PUBLIC rlc_pc_586
rlc_pc_586 LABEL BYTE
mov rax,[rsp+0FD0h]
PUBLIC rlc_pc_587
rlc_pc_587 LABEL BYTE
mov [rsp+00h],rax
PUBLIC rlc_pc_588
rlc_pc_588 LABEL BYTE
mov rax,[rsp+0FD8h]
PUBLIC rlc_pc_589
rlc_pc_589 LABEL BYTE
mov [rsp+08h],rax
PUBLIC rlc_pc_590
rlc_pc_590 LABEL BYTE
mov rax,[rsp+0FE0h]
PUBLIC rlc_pc_591
rlc_pc_591 LABEL BYTE
mov [rsp+010h],rax
PUBLIC rlc_pc_592
rlc_pc_592 LABEL BYTE
mov rax,[rsp+0FE8h]
PUBLIC rlc_pc_593
rlc_pc_593 LABEL BYTE
mov [rsp+018h],rax
PUBLIC rlc_pc_594
rlc_pc_594 LABEL BYTE
cmp qword ptr [rsp+0C0h],0
PUBLIC rlc_pc_595
rlc_pc_595 LABEL BYTE
je t3_refused_tail
PUBLIC rlc_pc_596
rlc_pc_596 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_597
rlc_pc_597 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_598
rlc_pc_598 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_599
rlc_pc_599 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_600
rlc_pc_600 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_601
rlc_pc_601 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_602
rlc_pc_602 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_603
rlc_pc_603 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_604
rlc_pc_604 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_605
rlc_pc_605 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_606
rlc_pc_606 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_607
rlc_pc_607 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_608
rlc_pc_608 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_609
rlc_pc_609 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_610
rlc_pc_610 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_611
rlc_pc_611 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_612
rlc_pc_612 LABEL BYTE
popfq
PUBLIC rlc_pc_613
rlc_pc_613 LABEL BYTE
call qword ptr [rlc_originals+24]
PUBLIC rlc_pc_614
rlc_pc_614 LABEL BYTE
mov [rsp+040h],rax
PUBLIC rlc_pc_615
rlc_pc_615 LABEL BYTE
mov [rsp+048h],rcx
PUBLIC rlc_pc_616
rlc_pc_616 LABEL BYTE
mov [rsp+050h],rdx
PUBLIC rlc_pc_617
rlc_pc_617 LABEL BYTE
mov [rsp+058h],rbx
PUBLIC rlc_pc_618
rlc_pc_618 LABEL BYTE
mov [rsp+060h],rbp
PUBLIC rlc_pc_619
rlc_pc_619 LABEL BYTE
mov [rsp+068h],rsi
PUBLIC rlc_pc_620
rlc_pc_620 LABEL BYTE
mov [rsp+070h],rdi
PUBLIC rlc_pc_621
rlc_pc_621 LABEL BYTE
mov [rsp+078h],r8
PUBLIC rlc_pc_622
rlc_pc_622 LABEL BYTE
mov [rsp+080h],r9
PUBLIC rlc_pc_623
rlc_pc_623 LABEL BYTE
mov [rsp+088h],r10
PUBLIC rlc_pc_624
rlc_pc_624 LABEL BYTE
mov [rsp+090h],r11
PUBLIC rlc_pc_625
rlc_pc_625 LABEL BYTE
mov [rsp+098h],r12
PUBLIC rlc_pc_626
rlc_pc_626 LABEL BYTE
mov [rsp+0A0h],r13
PUBLIC rlc_pc_627
rlc_pc_627 LABEL BYTE
mov [rsp+0A8h],r14
PUBLIC rlc_pc_628
rlc_pc_628 LABEL BYTE
mov [rsp+0B0h],r15
PUBLIC rlc_pc_629
rlc_pc_629 LABEL BYTE
pushfq
PUBLIC rlc_pc_630
rlc_pc_630 LABEL BYTE
pop qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_631
rlc_pc_631 LABEL BYTE
fxsave64 [rsp+100h]
PUBLIC rlc_pc_632
rlc_pc_632 LABEL BYTE
cld
PUBLIC rlc_pc_633
rlc_pc_633 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_634
rlc_pc_634 LABEL BYTE
je t3_post_saved
PUBLIC rlc_pc_635
rlc_pc_635 LABEL BYTE
xor ecx,ecx
PUBLIC rlc_pc_636
rlc_pc_636 LABEL BYTE
xgetbv
PUBLIC rlc_pc_637
rlc_pc_637 LABEL BYTE
cmp eax,dword ptr rlc_mask
PUBLIC rlc_pc_638
rlc_pc_638 LABEL BYTE
jne t3_post_mismatch
PUBLIC rlc_pc_639
rlc_pc_639 LABEL BYTE
cmp edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_640
rlc_pc_640 LABEL BYTE
jne t3_post_mismatch
PUBLIC rlc_pc_641
rlc_pc_641 LABEL BYTE
lea rdi,[rsp+33Fh]
PUBLIC rlc_pc_642
rlc_pc_642 LABEL BYTE
and rdi,-64
PUBLIC rlc_pc_643
rlc_pc_643 LABEL BYTE
mov r10,rdi
PUBLIC rlc_pc_644
rlc_pc_644 LABEL BYTE
xor eax,eax
PUBLIC rlc_pc_645
rlc_pc_645 LABEL BYTE
mov ecx,384
PUBLIC rlc_pc_646
rlc_pc_646 LABEL BYTE
rep stosq
PUBLIC rlc_pc_647
rlc_pc_647 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_648
rlc_pc_648 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_649
rlc_pc_649 LABEL BYTE
xsave64 [r10]
t3_post_saved:
PUBLIC rlc_pc_650
rlc_pc_650 LABEL BYTE
fninit
PUBLIC rlc_pc_651
rlc_pc_651 LABEL BYTE
ldmxcsr dword ptr rlc_helper_mxcsr
PUBLIC rlc_pc_652
rlc_pc_652 LABEL BYTE
mov ecx,3
PUBLIC rlc_pc_653
rlc_pc_653 LABEL BYTE
mov rdx,rsp
PUBLIC rlc_pc_654
rlc_pc_654 LABEL BYTE
mov r8,[rsp+0C0h]
PUBLIC rlc_pc_655
rlc_pc_655 LABEL BYTE
call rlc_post
PUBLIC rlc_pc_656
rlc_pc_656 LABEL BYTE
mov qword ptr [rsp+0C8h],0
PUBLIC rlc_pc_657
rlc_pc_657 LABEL BYTE
cmp qword ptr rlc_mask,0
PUBLIC rlc_pc_658
rlc_pc_658 LABEL BYTE
je t3_post_legacy
PUBLIC rlc_pc_659
rlc_pc_659 LABEL BYTE
lea r10,[rsp+33Fh]
PUBLIC rlc_pc_660
rlc_pc_660 LABEL BYTE
and r10,-64
PUBLIC rlc_pc_661
rlc_pc_661 LABEL BYTE
mov eax,dword ptr rlc_mask
PUBLIC rlc_pc_662
rlc_pc_662 LABEL BYTE
mov edx,dword ptr rlc_mask+4
PUBLIC rlc_pc_663
rlc_pc_663 LABEL BYTE
xrstor64 [r10]
t3_post_legacy:
PUBLIC rlc_pc_664
rlc_pc_664 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_665
rlc_pc_665 LABEL BYTE
jmp t3_post_restore
t3_post_mismatch:
PUBLIC rlc_pc_666
rlc_pc_666 LABEL BYTE
fxrstor64 [rsp+100h]
PUBLIC rlc_pc_667
rlc_pc_667 LABEL BYTE
mov qword ptr [rsp+0C8h],0
t3_post_restore:
PUBLIC rlc_pc_668
rlc_pc_668 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_669
rlc_pc_669 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_670
rlc_pc_670 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_671
rlc_pc_671 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_672
rlc_pc_672 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_673
rlc_pc_673 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_674
rlc_pc_674 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_675
rlc_pc_675 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_676
rlc_pc_676 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_677
rlc_pc_677 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_678
rlc_pc_678 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_679
rlc_pc_679 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_680
rlc_pc_680 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_681
rlc_pc_681 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_682
rlc_pc_682 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_683
rlc_pc_683 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_684
rlc_pc_684 LABEL BYTE
popfq
PUBLIC rlc_pc_685
rlc_pc_685 LABEL BYTE
lea rsp,[rsp+0FC8h]
PUBLIC rlc_pc_686
rlc_pc_686 LABEL BYTE
ret
t3_refused_tail:
PUBLIC rlc_pc_687
rlc_pc_687 LABEL BYTE
mov r15,[rsp+0B0h]
PUBLIC rlc_pc_688
rlc_pc_688 LABEL BYTE
mov r14,[rsp+0A8h]
PUBLIC rlc_pc_689
rlc_pc_689 LABEL BYTE
mov r13,[rsp+0A0h]
PUBLIC rlc_pc_690
rlc_pc_690 LABEL BYTE
mov r12,[rsp+098h]
PUBLIC rlc_pc_691
rlc_pc_691 LABEL BYTE
mov r11,[rsp+090h]
PUBLIC rlc_pc_692
rlc_pc_692 LABEL BYTE
mov r10,[rsp+088h]
PUBLIC rlc_pc_693
rlc_pc_693 LABEL BYTE
mov r9,[rsp+080h]
PUBLIC rlc_pc_694
rlc_pc_694 LABEL BYTE
mov r8,[rsp+078h]
PUBLIC rlc_pc_695
rlc_pc_695 LABEL BYTE
mov rdi,[rsp+070h]
PUBLIC rlc_pc_696
rlc_pc_696 LABEL BYTE
mov rsi,[rsp+068h]
PUBLIC rlc_pc_697
rlc_pc_697 LABEL BYTE
mov rbp,[rsp+060h]
PUBLIC rlc_pc_698
rlc_pc_698 LABEL BYTE
mov rbx,[rsp+058h]
PUBLIC rlc_pc_699
rlc_pc_699 LABEL BYTE
mov rdx,[rsp+050h]
PUBLIC rlc_pc_700
rlc_pc_700 LABEL BYTE
mov rcx,[rsp+048h]
PUBLIC rlc_pc_701
rlc_pc_701 LABEL BYTE
mov rax,[rsp+040h]
PUBLIC rlc_pc_702
rlc_pc_702 LABEL BYTE
push qword ptr [rsp+0FC0h]
PUBLIC rlc_pc_703
rlc_pc_703 LABEL BYTE
popfq
PUBLIC rlc_pc_704
rlc_pc_704 LABEL BYTE
lea rsp,[rsp+0FC8h]
PUBLIC rlc_pc_705
rlc_pc_705 LABEL BYTE
jmp qword ptr [rlc_originals+24]
rlc_adapter_3 ENDP
PUBLIC rlc_code_end
rlc_code_end LABEL BYTE
.const
rlc_helper_mxcsr DD 01F80h
ALIGN 4
rlc_uw_0 LABEL BYTE
DB 1,0,0,0
ALIGN 4
rlc_uw_1 LABEL BYTE
DB 1,0,1,0,0,2
DW 0
ALIGN 4
rlc_uw_2 LABEL BYTE
DB 1,0,2,0,0,1,249,1
ALIGN 4
rlc_uw_6 LABEL BYTE
DB 1,0,4,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_7 LABEL BYTE
DB 1,0,6,0,0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_8 LABEL BYTE
DB 1,0,8,0,0,100,13,0,0,84,12,0,0,52,11,0
DB 0,1,249,1
ALIGN 4
rlc_uw_9 LABEL BYTE
DB 1,0,10,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_14 LABEL BYTE
DB 1,0,12,0,0,196,19,0,0,116,14,0,0,100,13,0
DB 0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_15 LABEL BYTE
DB 1,0,14,0,0,212,20,0,0,196,19,0,0,116,14,0
DB 0,100,13,0,0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_16 LABEL BYTE
DB 1,0,16,0,0,228,21,0,0,212,20,0,0,196,19,0
DB 0,116,14,0,0,100,13,0,0,84,12,0,0,52,11,0
DB 0,1,249,1
ALIGN 4
rlc_uw_17 LABEL BYTE
DB 1,0,18,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_18 LABEL BYTE
DB 1,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
ALIGN 4
rlc_uw_20 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_84 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_85 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_102 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_103 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_156 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_157 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_158 LABEL BYTE
DB 1,0,0,0
ALIGN 4
rlc_uw_159 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_175 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_176 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_177 LABEL BYTE
DB 1,0,0,0
ALIGN 4
rlc_uw_179 LABEL BYTE
DB 1,0,1,0,0,2
DW 0
ALIGN 4
rlc_uw_180 LABEL BYTE
DB 1,0,2,0,0,1,249,1
ALIGN 4
rlc_uw_184 LABEL BYTE
DB 1,0,4,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_185 LABEL BYTE
DB 1,0,6,0,0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_186 LABEL BYTE
DB 1,0,8,0,0,100,13,0,0,84,12,0,0,52,11,0
DB 0,1,249,1
ALIGN 4
rlc_uw_187 LABEL BYTE
DB 1,0,10,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_192 LABEL BYTE
DB 1,0,12,0,0,196,19,0,0,116,14,0,0,100,13,0
DB 0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_193 LABEL BYTE
DB 1,0,14,0,0,212,20,0,0,196,19,0,0,116,14,0
DB 0,100,13,0,0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_194 LABEL BYTE
DB 1,0,16,0,0,228,21,0,0,212,20,0,0,196,19,0
DB 0,116,14,0,0,100,13,0,0,84,12,0,0,52,11,0
DB 0,1,249,1
ALIGN 4
rlc_uw_195 LABEL BYTE
DB 1,0,18,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_196 LABEL BYTE
DB 1,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
ALIGN 4
rlc_uw_198 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_260 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_261 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_278 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_279 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_332 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_333 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_334 LABEL BYTE
DB 1,0,0,0
ALIGN 4
rlc_uw_335 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_351 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_352 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_353 LABEL BYTE
DB 1,0,0,0
ALIGN 4
rlc_uw_355 LABEL BYTE
DB 1,0,1,0,0,2
DW 0
ALIGN 4
rlc_uw_356 LABEL BYTE
DB 1,0,2,0,0,1,249,1
ALIGN 4
rlc_uw_360 LABEL BYTE
DB 1,0,4,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_361 LABEL BYTE
DB 1,0,6,0,0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_362 LABEL BYTE
DB 1,0,8,0,0,100,13,0,0,84,12,0,0,52,11,0
DB 0,1,249,1
ALIGN 4
rlc_uw_363 LABEL BYTE
DB 1,0,10,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_368 LABEL BYTE
DB 1,0,12,0,0,196,19,0,0,116,14,0,0,100,13,0
DB 0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_369 LABEL BYTE
DB 1,0,14,0,0,212,20,0,0,196,19,0,0,116,14,0
DB 0,100,13,0,0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_370 LABEL BYTE
DB 1,0,16,0,0,228,21,0,0,212,20,0,0,196,19,0
DB 0,116,14,0,0,100,13,0,0,84,12,0,0,52,11,0
DB 0,1,249,1
ALIGN 4
rlc_uw_371 LABEL BYTE
DB 1,0,18,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_372 LABEL BYTE
DB 1,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
ALIGN 4
rlc_uw_374 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_436 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_437 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_454 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_455 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_508 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_509 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_510 LABEL BYTE
DB 1,0,0,0
ALIGN 4
rlc_uw_511 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_527 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_528 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_529 LABEL BYTE
DB 1,0,0,0
ALIGN 4
rlc_uw_531 LABEL BYTE
DB 1,0,1,0,0,2
DW 0
ALIGN 4
rlc_uw_532 LABEL BYTE
DB 1,0,2,0,0,1,249,1
ALIGN 4
rlc_uw_536 LABEL BYTE
DB 1,0,4,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_537 LABEL BYTE
DB 1,0,6,0,0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_538 LABEL BYTE
DB 1,0,8,0,0,100,13,0,0,84,12,0,0,52,11,0
DB 0,1,249,1
ALIGN 4
rlc_uw_539 LABEL BYTE
DB 1,0,10,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_544 LABEL BYTE
DB 1,0,12,0,0,196,19,0,0,116,14,0,0,100,13,0
DB 0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_545 LABEL BYTE
DB 1,0,14,0,0,212,20,0,0,196,19,0,0,116,14,0
DB 0,100,13,0,0,84,12,0,0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_546 LABEL BYTE
DB 1,0,16,0,0,228,21,0,0,212,20,0,0,196,19,0
DB 0,116,14,0,0,100,13,0,0,84,12,0,0,52,11,0
DB 0,1,249,1
ALIGN 4
rlc_uw_547 LABEL BYTE
DB 1,0,18,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,1,249,1
ALIGN 4
rlc_uw_548 LABEL BYTE
DB 1,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
ALIGN 4
rlc_uw_550 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_612 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_613 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_630 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_631 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_684 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_685 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_686 LABEL BYTE
DB 1,0,0,0
ALIGN 4
rlc_uw_687 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_703 LABEL BYTE
DB 17,0,48,0,0,244,23,0,0,228,22,0,0,212,21,0
DB 0,196,20,0,0,116,15,0,0,100,14,0,0,84,13,0
DB 0,52,12,0,0,249,152,2,0,0,0,233,136,2,0,0
DB 0,217,120,2,0,0,0,201,104,2,0,0,0,185,88,2
DB 0,0,0,169,72,2,0,0,0,153,56,2,0,0,0,137
DB 40,2,0,0,0,121,24,2,0,0,0,105,8,2,0,0
DB 0,1,250,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_704 LABEL BYTE
DB 17,0,38,0,0,244,22,0,0,228,21,0,0,212,20,0
DB 0,196,19,0,0,116,14,0,0,100,13,0,0,84,12,0
DB 0,52,11,0,0,248,41,0,0,232,40,0,0,216,39,0
DB 0,200,38,0,0,184,37,0,0,168,36,0,0,152,35,0
DB 0,136,34,0,0,120,33,0,0,104,32,0,0,1,249,1
DD imagerel rlc_abandon_handler
ALIGN 4
rlc_uw_705 LABEL BYTE
DB 1,0,0,0
rlcpdata SEGMENT ALIGN(4) READONLY ALIAS(".pdata")
DD imagerel rlc_pc_0,imagerel rlc_pc_1,imagerel rlc_uw_0
DD imagerel rlc_pc_1,imagerel rlc_pc_2,imagerel rlc_uw_1
DD imagerel rlc_pc_2,imagerel rlc_pc_6,imagerel rlc_uw_2
DD imagerel rlc_pc_6,imagerel rlc_pc_7,imagerel rlc_uw_6
DD imagerel rlc_pc_7,imagerel rlc_pc_8,imagerel rlc_uw_7
DD imagerel rlc_pc_8,imagerel rlc_pc_9,imagerel rlc_uw_8
DD imagerel rlc_pc_9,imagerel rlc_pc_14,imagerel rlc_uw_9
DD imagerel rlc_pc_14,imagerel rlc_pc_15,imagerel rlc_uw_14
DD imagerel rlc_pc_15,imagerel rlc_pc_16,imagerel rlc_uw_15
DD imagerel rlc_pc_16,imagerel rlc_pc_17,imagerel rlc_uw_16
DD imagerel rlc_pc_17,imagerel rlc_pc_18,imagerel rlc_uw_17
DD imagerel rlc_pc_18,imagerel rlc_pc_20,imagerel rlc_uw_18
DD imagerel rlc_pc_20,imagerel rlc_pc_84,imagerel rlc_uw_20
DD imagerel rlc_pc_84,imagerel rlc_pc_85,imagerel rlc_uw_84
DD imagerel rlc_pc_85,imagerel rlc_pc_102,imagerel rlc_uw_85
DD imagerel rlc_pc_102,imagerel rlc_pc_103,imagerel rlc_uw_102
DD imagerel rlc_pc_103,imagerel rlc_pc_156,imagerel rlc_uw_103
DD imagerel rlc_pc_156,imagerel rlc_pc_157,imagerel rlc_uw_156
DD imagerel rlc_pc_157,imagerel rlc_pc_158,imagerel rlc_uw_157
DD imagerel rlc_pc_158,imagerel rlc_pc_159,imagerel rlc_uw_158
DD imagerel rlc_pc_159,imagerel rlc_pc_175,imagerel rlc_uw_159
DD imagerel rlc_pc_175,imagerel rlc_pc_176,imagerel rlc_uw_175
DD imagerel rlc_pc_176,imagerel rlc_pc_177,imagerel rlc_uw_176
DD imagerel rlc_pc_177,imagerel rlc_pc_179,imagerel rlc_uw_177
DD imagerel rlc_pc_179,imagerel rlc_pc_180,imagerel rlc_uw_179
DD imagerel rlc_pc_180,imagerel rlc_pc_184,imagerel rlc_uw_180
DD imagerel rlc_pc_184,imagerel rlc_pc_185,imagerel rlc_uw_184
DD imagerel rlc_pc_185,imagerel rlc_pc_186,imagerel rlc_uw_185
DD imagerel rlc_pc_186,imagerel rlc_pc_187,imagerel rlc_uw_186
DD imagerel rlc_pc_187,imagerel rlc_pc_192,imagerel rlc_uw_187
DD imagerel rlc_pc_192,imagerel rlc_pc_193,imagerel rlc_uw_192
DD imagerel rlc_pc_193,imagerel rlc_pc_194,imagerel rlc_uw_193
DD imagerel rlc_pc_194,imagerel rlc_pc_195,imagerel rlc_uw_194
DD imagerel rlc_pc_195,imagerel rlc_pc_196,imagerel rlc_uw_195
DD imagerel rlc_pc_196,imagerel rlc_pc_198,imagerel rlc_uw_196
DD imagerel rlc_pc_198,imagerel rlc_pc_260,imagerel rlc_uw_198
DD imagerel rlc_pc_260,imagerel rlc_pc_261,imagerel rlc_uw_260
DD imagerel rlc_pc_261,imagerel rlc_pc_278,imagerel rlc_uw_261
DD imagerel rlc_pc_278,imagerel rlc_pc_279,imagerel rlc_uw_278
DD imagerel rlc_pc_279,imagerel rlc_pc_332,imagerel rlc_uw_279
DD imagerel rlc_pc_332,imagerel rlc_pc_333,imagerel rlc_uw_332
DD imagerel rlc_pc_333,imagerel rlc_pc_334,imagerel rlc_uw_333
DD imagerel rlc_pc_334,imagerel rlc_pc_335,imagerel rlc_uw_334
DD imagerel rlc_pc_335,imagerel rlc_pc_351,imagerel rlc_uw_335
DD imagerel rlc_pc_351,imagerel rlc_pc_352,imagerel rlc_uw_351
DD imagerel rlc_pc_352,imagerel rlc_pc_353,imagerel rlc_uw_352
DD imagerel rlc_pc_353,imagerel rlc_pc_355,imagerel rlc_uw_353
DD imagerel rlc_pc_355,imagerel rlc_pc_356,imagerel rlc_uw_355
DD imagerel rlc_pc_356,imagerel rlc_pc_360,imagerel rlc_uw_356
DD imagerel rlc_pc_360,imagerel rlc_pc_361,imagerel rlc_uw_360
DD imagerel rlc_pc_361,imagerel rlc_pc_362,imagerel rlc_uw_361
DD imagerel rlc_pc_362,imagerel rlc_pc_363,imagerel rlc_uw_362
DD imagerel rlc_pc_363,imagerel rlc_pc_368,imagerel rlc_uw_363
DD imagerel rlc_pc_368,imagerel rlc_pc_369,imagerel rlc_uw_368
DD imagerel rlc_pc_369,imagerel rlc_pc_370,imagerel rlc_uw_369
DD imagerel rlc_pc_370,imagerel rlc_pc_371,imagerel rlc_uw_370
DD imagerel rlc_pc_371,imagerel rlc_pc_372,imagerel rlc_uw_371
DD imagerel rlc_pc_372,imagerel rlc_pc_374,imagerel rlc_uw_372
DD imagerel rlc_pc_374,imagerel rlc_pc_436,imagerel rlc_uw_374
DD imagerel rlc_pc_436,imagerel rlc_pc_437,imagerel rlc_uw_436
DD imagerel rlc_pc_437,imagerel rlc_pc_454,imagerel rlc_uw_437
DD imagerel rlc_pc_454,imagerel rlc_pc_455,imagerel rlc_uw_454
DD imagerel rlc_pc_455,imagerel rlc_pc_508,imagerel rlc_uw_455
DD imagerel rlc_pc_508,imagerel rlc_pc_509,imagerel rlc_uw_508
DD imagerel rlc_pc_509,imagerel rlc_pc_510,imagerel rlc_uw_509
DD imagerel rlc_pc_510,imagerel rlc_pc_511,imagerel rlc_uw_510
DD imagerel rlc_pc_511,imagerel rlc_pc_527,imagerel rlc_uw_511
DD imagerel rlc_pc_527,imagerel rlc_pc_528,imagerel rlc_uw_527
DD imagerel rlc_pc_528,imagerel rlc_pc_529,imagerel rlc_uw_528
DD imagerel rlc_pc_529,imagerel rlc_pc_531,imagerel rlc_uw_529
DD imagerel rlc_pc_531,imagerel rlc_pc_532,imagerel rlc_uw_531
DD imagerel rlc_pc_532,imagerel rlc_pc_536,imagerel rlc_uw_532
DD imagerel rlc_pc_536,imagerel rlc_pc_537,imagerel rlc_uw_536
DD imagerel rlc_pc_537,imagerel rlc_pc_538,imagerel rlc_uw_537
DD imagerel rlc_pc_538,imagerel rlc_pc_539,imagerel rlc_uw_538
DD imagerel rlc_pc_539,imagerel rlc_pc_544,imagerel rlc_uw_539
DD imagerel rlc_pc_544,imagerel rlc_pc_545,imagerel rlc_uw_544
DD imagerel rlc_pc_545,imagerel rlc_pc_546,imagerel rlc_uw_545
DD imagerel rlc_pc_546,imagerel rlc_pc_547,imagerel rlc_uw_546
DD imagerel rlc_pc_547,imagerel rlc_pc_548,imagerel rlc_uw_547
DD imagerel rlc_pc_548,imagerel rlc_pc_550,imagerel rlc_uw_548
DD imagerel rlc_pc_550,imagerel rlc_pc_612,imagerel rlc_uw_550
DD imagerel rlc_pc_612,imagerel rlc_pc_613,imagerel rlc_uw_612
DD imagerel rlc_pc_613,imagerel rlc_pc_630,imagerel rlc_uw_613
DD imagerel rlc_pc_630,imagerel rlc_pc_631,imagerel rlc_uw_630
DD imagerel rlc_pc_631,imagerel rlc_pc_684,imagerel rlc_uw_631
DD imagerel rlc_pc_684,imagerel rlc_pc_685,imagerel rlc_uw_684
DD imagerel rlc_pc_685,imagerel rlc_pc_686,imagerel rlc_uw_685
DD imagerel rlc_pc_686,imagerel rlc_pc_687,imagerel rlc_uw_686
DD imagerel rlc_pc_687,imagerel rlc_pc_703,imagerel rlc_uw_687
DD imagerel rlc_pc_703,imagerel rlc_pc_704,imagerel rlc_uw_703
DD imagerel rlc_pc_704,imagerel rlc_pc_705,imagerel rlc_uw_704
DD imagerel rlc_pc_705,imagerel rlc_code_end,imagerel rlc_uw_705
rlcpdata ENDS
.const
PUBLIC rlc_pc_table,rlc_pc_count
rlc_pc_count DD 706
ALIGN 8
rlc_pc_table LABEL QWORD
DQ rlc_pc_0
DD 0,0,0,0
DQ rlc_pc_1
DD 8,0,0,0
DQ rlc_pc_2
DD 4040,0,0,0
DQ rlc_pc_3
DD 4040,0,0,0
DQ rlc_pc_4
DD 4040,0,0,0
DQ rlc_pc_5
DD 4040,0,0,0
DQ rlc_pc_6
DD 4040,8,0,0
DQ rlc_pc_7
DD 4040,24,0,0
DQ rlc_pc_8
DD 4040,56,0,0
DQ rlc_pc_9
DD 4040,120,0,0
DQ rlc_pc_10
DD 4040,120,0,0
DQ rlc_pc_11
DD 4040,120,0,0
DQ rlc_pc_12
DD 4040,120,0,0
DQ rlc_pc_13
DD 4040,120,0,0
DQ rlc_pc_14
DD 4040,2168,0,0
DQ rlc_pc_15
DD 4040,6264,0,0
DQ rlc_pc_16
DD 4040,14456,0,0
DQ rlc_pc_17
DD 4040,30840,0,0
DQ rlc_pc_18
DD 4040,30840,1,0
DQ rlc_pc_19
DD 4040,30840,1,0
DQ rlc_pc_20
DD 4040,30840,1,0
DQ rlc_pc_21
DD 4040,30840,1,0
DQ rlc_pc_22
DD 4040,30840,1,0
DQ rlc_pc_23
DD 4040,30840,1,0
DQ rlc_pc_24
DD 4040,30840,1,0
DQ rlc_pc_25
DD 4040,30840,1,0
DQ rlc_pc_26
DD 4040,30840,1,0
DQ rlc_pc_27
DD 4040,30840,1,0
DQ rlc_pc_28
DD 4040,30840,1,0
DQ rlc_pc_29
DD 4040,30840,1,0
DQ rlc_pc_30
DD 4040,30840,1,0
DQ rlc_pc_31
DD 4040,30840,1,0
DQ rlc_pc_32
DD 4040,30840,1,0
DQ rlc_pc_33
DD 4040,30840,1,0
DQ rlc_pc_34
DD 4040,30840,1,0
DQ rlc_pc_35
DD 4040,30840,1,0
DQ rlc_pc_36
DD 4040,30840,1,0
DQ rlc_pc_37
DD 4040,30840,1,0
DQ rlc_pc_38
DD 4040,30840,1,0
DQ rlc_pc_39
DD 4040,30840,1,0
DQ rlc_pc_40
DD 4040,30840,1,0
DQ rlc_pc_41
DD 4040,30840,1,0
DQ rlc_pc_42
DD 4040,30840,1,0
DQ rlc_pc_43
DD 4040,30840,1,0
DQ rlc_pc_44
DD 4040,30840,1,0
DQ rlc_pc_45
DD 4040,30840,1,0
DQ rlc_pc_46
DD 4040,30840,1,0
DQ rlc_pc_47
DD 4040,30840,1,0
DQ rlc_pc_48
DD 4040,30840,1,0
DQ rlc_pc_49
DD 4040,30840,1,0
DQ rlc_pc_50
DD 4040,30840,1,0
DQ rlc_pc_51
DD 4040,30840,1,0
DQ rlc_pc_52
DD 4040,30840,1,0
DQ rlc_pc_53
DD 4040,30840,1,0
DQ rlc_pc_54
DD 4040,30840,1,0
DQ rlc_pc_55
DD 4040,30840,1,0
DQ rlc_pc_56
DD 4040,30840,1,0
DQ rlc_pc_57
DD 4040,30840,1,0
DQ rlc_pc_58
DD 4040,30840,1,0
DQ rlc_pc_59
DD 4040,30840,1,0
DQ rlc_pc_60
DD 4040,30840,1,0
DQ rlc_pc_61
DD 4040,30840,1,0
DQ rlc_pc_62
DD 4040,30840,1,0
DQ rlc_pc_63
DD 4040,30840,1,0
DQ rlc_pc_64
DD 4040,30840,1,0
DQ rlc_pc_65
DD 4040,30840,1,0
DQ rlc_pc_66
DD 4040,30840,1,0
DQ rlc_pc_67
DD 4040,30840,1,0
DQ rlc_pc_68
DD 4040,30840,1,0
DQ rlc_pc_69
DD 4040,30840,1,0
DQ rlc_pc_70
DD 4040,30840,1,0
DQ rlc_pc_71
DD 4040,30840,1,0
DQ rlc_pc_72
DD 4040,30840,1,0
DQ rlc_pc_73
DD 4040,30840,1,0
DQ rlc_pc_74
DD 4040,30840,1,0
DQ rlc_pc_75
DD 4040,30840,1,0
DQ rlc_pc_76
DD 4040,30840,1,0
DQ rlc_pc_77
DD 4040,30840,1,0
DQ rlc_pc_78
DD 4040,30840,1,0
DQ rlc_pc_79
DD 4040,30840,1,0
DQ rlc_pc_80
DD 4040,30840,1,0
DQ rlc_pc_81
DD 4040,30840,1,0
DQ rlc_pc_82
DD 4040,30840,1,0
DQ rlc_pc_83
DD 4040,30840,1,0
DQ rlc_pc_84
DD 4048,30840,1,0
DQ rlc_pc_85
DD 4040,30840,1,0
DQ rlc_pc_86
DD 4040,30840,1,0
DQ rlc_pc_87
DD 4040,30840,1,0
DQ rlc_pc_88
DD 4040,30840,1,0
DQ rlc_pc_89
DD 4040,30840,1,0
DQ rlc_pc_90
DD 4040,30840,1,0
DQ rlc_pc_91
DD 4040,30840,1,0
DQ rlc_pc_92
DD 4040,30840,1,0
DQ rlc_pc_93
DD 4040,30840,1,0
DQ rlc_pc_94
DD 4040,30840,1,0
DQ rlc_pc_95
DD 4040,30840,1,0
DQ rlc_pc_96
DD 4040,30840,1,0
DQ rlc_pc_97
DD 4040,30840,1,0
DQ rlc_pc_98
DD 4040,30840,1,0
DQ rlc_pc_99
DD 4040,30840,1,0
DQ rlc_pc_100
DD 4040,30840,1,0
DQ rlc_pc_101
DD 4040,30840,1,0
DQ rlc_pc_102
DD 4048,30840,1,0
DQ rlc_pc_103
DD 4040,30840,1,0
DQ rlc_pc_104
DD 4040,30840,1,0
DQ rlc_pc_105
DD 4040,30840,1,0
DQ rlc_pc_106
DD 4040,30840,1,0
DQ rlc_pc_107
DD 4040,30840,1,0
DQ rlc_pc_108
DD 4040,30840,1,0
DQ rlc_pc_109
DD 4040,30840,1,0
DQ rlc_pc_110
DD 4040,30840,1,0
DQ rlc_pc_111
DD 4040,30840,1,0
DQ rlc_pc_112
DD 4040,30840,1,0
DQ rlc_pc_113
DD 4040,30840,1,0
DQ rlc_pc_114
DD 4040,30840,1,0
DQ rlc_pc_115
DD 4040,30840,1,0
DQ rlc_pc_116
DD 4040,30840,1,0
DQ rlc_pc_117
DD 4040,30840,1,0
DQ rlc_pc_118
DD 4040,30840,1,0
DQ rlc_pc_119
DD 4040,30840,1,0
DQ rlc_pc_120
DD 4040,30840,1,0
DQ rlc_pc_121
DD 4040,30840,1,0
DQ rlc_pc_122
DD 4040,30840,1,0
DQ rlc_pc_123
DD 4040,30840,1,0
DQ rlc_pc_124
DD 4040,30840,1,0
DQ rlc_pc_125
DD 4040,30840,1,0
DQ rlc_pc_126
DD 4040,30840,1,0
DQ rlc_pc_127
DD 4040,30840,1,0
DQ rlc_pc_128
DD 4040,30840,1,0
DQ rlc_pc_129
DD 4040,30840,1,0
DQ rlc_pc_130
DD 4040,30840,1,0
DQ rlc_pc_131
DD 4040,30840,1,0
DQ rlc_pc_132
DD 4040,30840,1,0
DQ rlc_pc_133
DD 4040,30840,1,0
DQ rlc_pc_134
DD 4040,30840,1,0
DQ rlc_pc_135
DD 4040,30840,1,0
DQ rlc_pc_136
DD 4040,30840,1,0
DQ rlc_pc_137
DD 4040,30840,1,0
DQ rlc_pc_138
DD 4040,30840,1,0
DQ rlc_pc_139
DD 4040,30840,1,0
DQ rlc_pc_140
DD 4040,30840,1,0
DQ rlc_pc_141
DD 4040,30840,1,0
DQ rlc_pc_142
DD 4040,30840,1,0
DQ rlc_pc_143
DD 4040,30840,1,0
DQ rlc_pc_144
DD 4040,30840,1,0
DQ rlc_pc_145
DD 4040,30840,1,0
DQ rlc_pc_146
DD 4040,30840,1,0
DQ rlc_pc_147
DD 4040,30840,1,0
DQ rlc_pc_148
DD 4040,30840,1,0
DQ rlc_pc_149
DD 4040,30840,1,0
DQ rlc_pc_150
DD 4040,30840,1,0
DQ rlc_pc_151
DD 4040,30840,1,0
DQ rlc_pc_152
DD 4040,30840,1,0
DQ rlc_pc_153
DD 4040,30840,1,0
DQ rlc_pc_154
DD 4040,30840,1,0
DQ rlc_pc_155
DD 4040,30840,1,0
DQ rlc_pc_156
DD 4048,30840,1,0
DQ rlc_pc_157
DD 4040,30840,1,0
DQ rlc_pc_158
DD 0,0,0,0
DQ rlc_pc_159
DD 4040,30840,1,0
DQ rlc_pc_160
DD 4040,30840,1,0
DQ rlc_pc_161
DD 4040,30840,1,0
DQ rlc_pc_162
DD 4040,30840,1,0
DQ rlc_pc_163
DD 4040,30840,1,0
DQ rlc_pc_164
DD 4040,30840,1,0
DQ rlc_pc_165
DD 4040,30840,1,0
DQ rlc_pc_166
DD 4040,30840,1,0
DQ rlc_pc_167
DD 4040,30840,1,0
DQ rlc_pc_168
DD 4040,30840,1,0
DQ rlc_pc_169
DD 4040,30840,1,0
DQ rlc_pc_170
DD 4040,30840,1,0
DQ rlc_pc_171
DD 4040,30840,1,0
DQ rlc_pc_172
DD 4040,30840,1,0
DQ rlc_pc_173
DD 4040,30840,1,0
DQ rlc_pc_174
DD 4040,30840,1,0
DQ rlc_pc_175
DD 4048,30840,1,0
DQ rlc_pc_176
DD 4040,30840,1,0
DQ rlc_pc_177
DD 0,0,0,0
DQ rlc_pc_178
DD 0,0,0,0
DQ rlc_pc_179
DD 8,0,0,0
DQ rlc_pc_180
DD 4040,0,0,0
DQ rlc_pc_181
DD 4040,0,0,0
DQ rlc_pc_182
DD 4040,0,0,0
DQ rlc_pc_183
DD 4040,0,0,0
DQ rlc_pc_184
DD 4040,8,0,0
DQ rlc_pc_185
DD 4040,24,0,0
DQ rlc_pc_186
DD 4040,56,0,0
DQ rlc_pc_187
DD 4040,120,0,0
DQ rlc_pc_188
DD 4040,120,0,0
DQ rlc_pc_189
DD 4040,120,0,0
DQ rlc_pc_190
DD 4040,120,0,0
DQ rlc_pc_191
DD 4040,120,0,0
DQ rlc_pc_192
DD 4040,2168,0,0
DQ rlc_pc_193
DD 4040,6264,0,0
DQ rlc_pc_194
DD 4040,14456,0,0
DQ rlc_pc_195
DD 4040,30840,0,0
DQ rlc_pc_196
DD 4040,30840,1,0
DQ rlc_pc_197
DD 4040,30840,1,0
DQ rlc_pc_198
DD 4040,30840,1,0
DQ rlc_pc_199
DD 4040,30840,1,0
DQ rlc_pc_200
DD 4040,30840,1,0
DQ rlc_pc_201
DD 4040,30840,1,0
DQ rlc_pc_202
DD 4040,30840,1,0
DQ rlc_pc_203
DD 4040,30840,1,0
DQ rlc_pc_204
DD 4040,30840,1,0
DQ rlc_pc_205
DD 4040,30840,1,0
DQ rlc_pc_206
DD 4040,30840,1,0
DQ rlc_pc_207
DD 4040,30840,1,0
DQ rlc_pc_208
DD 4040,30840,1,0
DQ rlc_pc_209
DD 4040,30840,1,0
DQ rlc_pc_210
DD 4040,30840,1,0
DQ rlc_pc_211
DD 4040,30840,1,0
DQ rlc_pc_212
DD 4040,30840,1,0
DQ rlc_pc_213
DD 4040,30840,1,0
DQ rlc_pc_214
DD 4040,30840,1,0
DQ rlc_pc_215
DD 4040,30840,1,0
DQ rlc_pc_216
DD 4040,30840,1,0
DQ rlc_pc_217
DD 4040,30840,1,0
DQ rlc_pc_218
DD 4040,30840,1,0
DQ rlc_pc_219
DD 4040,30840,1,0
DQ rlc_pc_220
DD 4040,30840,1,0
DQ rlc_pc_221
DD 4040,30840,1,0
DQ rlc_pc_222
DD 4040,30840,1,0
DQ rlc_pc_223
DD 4040,30840,1,0
DQ rlc_pc_224
DD 4040,30840,1,0
DQ rlc_pc_225
DD 4040,30840,1,0
DQ rlc_pc_226
DD 4040,30840,1,0
DQ rlc_pc_227
DD 4040,30840,1,0
DQ rlc_pc_228
DD 4040,30840,1,0
DQ rlc_pc_229
DD 4040,30840,1,0
DQ rlc_pc_230
DD 4040,30840,1,0
DQ rlc_pc_231
DD 4040,30840,1,0
DQ rlc_pc_232
DD 4040,30840,1,0
DQ rlc_pc_233
DD 4040,30840,1,0
DQ rlc_pc_234
DD 4040,30840,1,0
DQ rlc_pc_235
DD 4040,30840,1,0
DQ rlc_pc_236
DD 4040,30840,1,0
DQ rlc_pc_237
DD 4040,30840,1,0
DQ rlc_pc_238
DD 4040,30840,1,0
DQ rlc_pc_239
DD 4040,30840,1,0
DQ rlc_pc_240
DD 4040,30840,1,0
DQ rlc_pc_241
DD 4040,30840,1,0
DQ rlc_pc_242
DD 4040,30840,1,0
DQ rlc_pc_243
DD 4040,30840,1,0
DQ rlc_pc_244
DD 4040,30840,1,0
DQ rlc_pc_245
DD 4040,30840,1,0
DQ rlc_pc_246
DD 4040,30840,1,0
DQ rlc_pc_247
DD 4040,30840,1,0
DQ rlc_pc_248
DD 4040,30840,1,0
DQ rlc_pc_249
DD 4040,30840,1,0
DQ rlc_pc_250
DD 4040,30840,1,0
DQ rlc_pc_251
DD 4040,30840,1,0
DQ rlc_pc_252
DD 4040,30840,1,0
DQ rlc_pc_253
DD 4040,30840,1,0
DQ rlc_pc_254
DD 4040,30840,1,0
DQ rlc_pc_255
DD 4040,30840,1,0
DQ rlc_pc_256
DD 4040,30840,1,0
DQ rlc_pc_257
DD 4040,30840,1,0
DQ rlc_pc_258
DD 4040,30840,1,0
DQ rlc_pc_259
DD 4040,30840,1,0
DQ rlc_pc_260
DD 4048,30840,1,0
DQ rlc_pc_261
DD 4040,30840,1,0
DQ rlc_pc_262
DD 4040,30840,1,0
DQ rlc_pc_263
DD 4040,30840,1,0
DQ rlc_pc_264
DD 4040,30840,1,0
DQ rlc_pc_265
DD 4040,30840,1,0
DQ rlc_pc_266
DD 4040,30840,1,0
DQ rlc_pc_267
DD 4040,30840,1,0
DQ rlc_pc_268
DD 4040,30840,1,0
DQ rlc_pc_269
DD 4040,30840,1,0
DQ rlc_pc_270
DD 4040,30840,1,0
DQ rlc_pc_271
DD 4040,30840,1,0
DQ rlc_pc_272
DD 4040,30840,1,0
DQ rlc_pc_273
DD 4040,30840,1,0
DQ rlc_pc_274
DD 4040,30840,1,0
DQ rlc_pc_275
DD 4040,30840,1,0
DQ rlc_pc_276
DD 4040,30840,1,0
DQ rlc_pc_277
DD 4040,30840,1,0
DQ rlc_pc_278
DD 4048,30840,1,0
DQ rlc_pc_279
DD 4040,30840,1,0
DQ rlc_pc_280
DD 4040,30840,1,0
DQ rlc_pc_281
DD 4040,30840,1,0
DQ rlc_pc_282
DD 4040,30840,1,0
DQ rlc_pc_283
DD 4040,30840,1,0
DQ rlc_pc_284
DD 4040,30840,1,0
DQ rlc_pc_285
DD 4040,30840,1,0
DQ rlc_pc_286
DD 4040,30840,1,0
DQ rlc_pc_287
DD 4040,30840,1,0
DQ rlc_pc_288
DD 4040,30840,1,0
DQ rlc_pc_289
DD 4040,30840,1,0
DQ rlc_pc_290
DD 4040,30840,1,0
DQ rlc_pc_291
DD 4040,30840,1,0
DQ rlc_pc_292
DD 4040,30840,1,0
DQ rlc_pc_293
DD 4040,30840,1,0
DQ rlc_pc_294
DD 4040,30840,1,0
DQ rlc_pc_295
DD 4040,30840,1,0
DQ rlc_pc_296
DD 4040,30840,1,0
DQ rlc_pc_297
DD 4040,30840,1,0
DQ rlc_pc_298
DD 4040,30840,1,0
DQ rlc_pc_299
DD 4040,30840,1,0
DQ rlc_pc_300
DD 4040,30840,1,0
DQ rlc_pc_301
DD 4040,30840,1,0
DQ rlc_pc_302
DD 4040,30840,1,0
DQ rlc_pc_303
DD 4040,30840,1,0
DQ rlc_pc_304
DD 4040,30840,1,0
DQ rlc_pc_305
DD 4040,30840,1,0
DQ rlc_pc_306
DD 4040,30840,1,0
DQ rlc_pc_307
DD 4040,30840,1,0
DQ rlc_pc_308
DD 4040,30840,1,0
DQ rlc_pc_309
DD 4040,30840,1,0
DQ rlc_pc_310
DD 4040,30840,1,0
DQ rlc_pc_311
DD 4040,30840,1,0
DQ rlc_pc_312
DD 4040,30840,1,0
DQ rlc_pc_313
DD 4040,30840,1,0
DQ rlc_pc_314
DD 4040,30840,1,0
DQ rlc_pc_315
DD 4040,30840,1,0
DQ rlc_pc_316
DD 4040,30840,1,0
DQ rlc_pc_317
DD 4040,30840,1,0
DQ rlc_pc_318
DD 4040,30840,1,0
DQ rlc_pc_319
DD 4040,30840,1,0
DQ rlc_pc_320
DD 4040,30840,1,0
DQ rlc_pc_321
DD 4040,30840,1,0
DQ rlc_pc_322
DD 4040,30840,1,0
DQ rlc_pc_323
DD 4040,30840,1,0
DQ rlc_pc_324
DD 4040,30840,1,0
DQ rlc_pc_325
DD 4040,30840,1,0
DQ rlc_pc_326
DD 4040,30840,1,0
DQ rlc_pc_327
DD 4040,30840,1,0
DQ rlc_pc_328
DD 4040,30840,1,0
DQ rlc_pc_329
DD 4040,30840,1,0
DQ rlc_pc_330
DD 4040,30840,1,0
DQ rlc_pc_331
DD 4040,30840,1,0
DQ rlc_pc_332
DD 4048,30840,1,0
DQ rlc_pc_333
DD 4040,30840,1,0
DQ rlc_pc_334
DD 0,0,0,0
DQ rlc_pc_335
DD 4040,30840,1,0
DQ rlc_pc_336
DD 4040,30840,1,0
DQ rlc_pc_337
DD 4040,30840,1,0
DQ rlc_pc_338
DD 4040,30840,1,0
DQ rlc_pc_339
DD 4040,30840,1,0
DQ rlc_pc_340
DD 4040,30840,1,0
DQ rlc_pc_341
DD 4040,30840,1,0
DQ rlc_pc_342
DD 4040,30840,1,0
DQ rlc_pc_343
DD 4040,30840,1,0
DQ rlc_pc_344
DD 4040,30840,1,0
DQ rlc_pc_345
DD 4040,30840,1,0
DQ rlc_pc_346
DD 4040,30840,1,0
DQ rlc_pc_347
DD 4040,30840,1,0
DQ rlc_pc_348
DD 4040,30840,1,0
DQ rlc_pc_349
DD 4040,30840,1,0
DQ rlc_pc_350
DD 4040,30840,1,0
DQ rlc_pc_351
DD 4048,30840,1,0
DQ rlc_pc_352
DD 4040,30840,1,0
DQ rlc_pc_353
DD 0,0,0,0
DQ rlc_pc_354
DD 0,0,0,0
DQ rlc_pc_355
DD 8,0,0,0
DQ rlc_pc_356
DD 4040,0,0,0
DQ rlc_pc_357
DD 4040,0,0,0
DQ rlc_pc_358
DD 4040,0,0,0
DQ rlc_pc_359
DD 4040,0,0,0
DQ rlc_pc_360
DD 4040,8,0,0
DQ rlc_pc_361
DD 4040,24,0,0
DQ rlc_pc_362
DD 4040,56,0,0
DQ rlc_pc_363
DD 4040,120,0,0
DQ rlc_pc_364
DD 4040,120,0,0
DQ rlc_pc_365
DD 4040,120,0,0
DQ rlc_pc_366
DD 4040,120,0,0
DQ rlc_pc_367
DD 4040,120,0,0
DQ rlc_pc_368
DD 4040,2168,0,0
DQ rlc_pc_369
DD 4040,6264,0,0
DQ rlc_pc_370
DD 4040,14456,0,0
DQ rlc_pc_371
DD 4040,30840,0,0
DQ rlc_pc_372
DD 4040,30840,1,0
DQ rlc_pc_373
DD 4040,30840,1,0
DQ rlc_pc_374
DD 4040,30840,1,0
DQ rlc_pc_375
DD 4040,30840,1,0
DQ rlc_pc_376
DD 4040,30840,1,0
DQ rlc_pc_377
DD 4040,30840,1,0
DQ rlc_pc_378
DD 4040,30840,1,0
DQ rlc_pc_379
DD 4040,30840,1,0
DQ rlc_pc_380
DD 4040,30840,1,0
DQ rlc_pc_381
DD 4040,30840,1,0
DQ rlc_pc_382
DD 4040,30840,1,0
DQ rlc_pc_383
DD 4040,30840,1,0
DQ rlc_pc_384
DD 4040,30840,1,0
DQ rlc_pc_385
DD 4040,30840,1,0
DQ rlc_pc_386
DD 4040,30840,1,0
DQ rlc_pc_387
DD 4040,30840,1,0
DQ rlc_pc_388
DD 4040,30840,1,0
DQ rlc_pc_389
DD 4040,30840,1,0
DQ rlc_pc_390
DD 4040,30840,1,0
DQ rlc_pc_391
DD 4040,30840,1,0
DQ rlc_pc_392
DD 4040,30840,1,0
DQ rlc_pc_393
DD 4040,30840,1,0
DQ rlc_pc_394
DD 4040,30840,1,0
DQ rlc_pc_395
DD 4040,30840,1,0
DQ rlc_pc_396
DD 4040,30840,1,0
DQ rlc_pc_397
DD 4040,30840,1,0
DQ rlc_pc_398
DD 4040,30840,1,0
DQ rlc_pc_399
DD 4040,30840,1,0
DQ rlc_pc_400
DD 4040,30840,1,0
DQ rlc_pc_401
DD 4040,30840,1,0
DQ rlc_pc_402
DD 4040,30840,1,0
DQ rlc_pc_403
DD 4040,30840,1,0
DQ rlc_pc_404
DD 4040,30840,1,0
DQ rlc_pc_405
DD 4040,30840,1,0
DQ rlc_pc_406
DD 4040,30840,1,0
DQ rlc_pc_407
DD 4040,30840,1,0
DQ rlc_pc_408
DD 4040,30840,1,0
DQ rlc_pc_409
DD 4040,30840,1,0
DQ rlc_pc_410
DD 4040,30840,1,0
DQ rlc_pc_411
DD 4040,30840,1,0
DQ rlc_pc_412
DD 4040,30840,1,0
DQ rlc_pc_413
DD 4040,30840,1,0
DQ rlc_pc_414
DD 4040,30840,1,0
DQ rlc_pc_415
DD 4040,30840,1,0
DQ rlc_pc_416
DD 4040,30840,1,0
DQ rlc_pc_417
DD 4040,30840,1,0
DQ rlc_pc_418
DD 4040,30840,1,0
DQ rlc_pc_419
DD 4040,30840,1,0
DQ rlc_pc_420
DD 4040,30840,1,0
DQ rlc_pc_421
DD 4040,30840,1,0
DQ rlc_pc_422
DD 4040,30840,1,0
DQ rlc_pc_423
DD 4040,30840,1,0
DQ rlc_pc_424
DD 4040,30840,1,0
DQ rlc_pc_425
DD 4040,30840,1,0
DQ rlc_pc_426
DD 4040,30840,1,0
DQ rlc_pc_427
DD 4040,30840,1,0
DQ rlc_pc_428
DD 4040,30840,1,0
DQ rlc_pc_429
DD 4040,30840,1,0
DQ rlc_pc_430
DD 4040,30840,1,0
DQ rlc_pc_431
DD 4040,30840,1,0
DQ rlc_pc_432
DD 4040,30840,1,0
DQ rlc_pc_433
DD 4040,30840,1,0
DQ rlc_pc_434
DD 4040,30840,1,0
DQ rlc_pc_435
DD 4040,30840,1,0
DQ rlc_pc_436
DD 4048,30840,1,0
DQ rlc_pc_437
DD 4040,30840,1,0
DQ rlc_pc_438
DD 4040,30840,1,0
DQ rlc_pc_439
DD 4040,30840,1,0
DQ rlc_pc_440
DD 4040,30840,1,0
DQ rlc_pc_441
DD 4040,30840,1,0
DQ rlc_pc_442
DD 4040,30840,1,0
DQ rlc_pc_443
DD 4040,30840,1,0
DQ rlc_pc_444
DD 4040,30840,1,0
DQ rlc_pc_445
DD 4040,30840,1,0
DQ rlc_pc_446
DD 4040,30840,1,0
DQ rlc_pc_447
DD 4040,30840,1,0
DQ rlc_pc_448
DD 4040,30840,1,0
DQ rlc_pc_449
DD 4040,30840,1,0
DQ rlc_pc_450
DD 4040,30840,1,0
DQ rlc_pc_451
DD 4040,30840,1,0
DQ rlc_pc_452
DD 4040,30840,1,0
DQ rlc_pc_453
DD 4040,30840,1,0
DQ rlc_pc_454
DD 4048,30840,1,0
DQ rlc_pc_455
DD 4040,30840,1,0
DQ rlc_pc_456
DD 4040,30840,1,0
DQ rlc_pc_457
DD 4040,30840,1,0
DQ rlc_pc_458
DD 4040,30840,1,0
DQ rlc_pc_459
DD 4040,30840,1,0
DQ rlc_pc_460
DD 4040,30840,1,0
DQ rlc_pc_461
DD 4040,30840,1,0
DQ rlc_pc_462
DD 4040,30840,1,0
DQ rlc_pc_463
DD 4040,30840,1,0
DQ rlc_pc_464
DD 4040,30840,1,0
DQ rlc_pc_465
DD 4040,30840,1,0
DQ rlc_pc_466
DD 4040,30840,1,0
DQ rlc_pc_467
DD 4040,30840,1,0
DQ rlc_pc_468
DD 4040,30840,1,0
DQ rlc_pc_469
DD 4040,30840,1,0
DQ rlc_pc_470
DD 4040,30840,1,0
DQ rlc_pc_471
DD 4040,30840,1,0
DQ rlc_pc_472
DD 4040,30840,1,0
DQ rlc_pc_473
DD 4040,30840,1,0
DQ rlc_pc_474
DD 4040,30840,1,0
DQ rlc_pc_475
DD 4040,30840,1,0
DQ rlc_pc_476
DD 4040,30840,1,0
DQ rlc_pc_477
DD 4040,30840,1,0
DQ rlc_pc_478
DD 4040,30840,1,0
DQ rlc_pc_479
DD 4040,30840,1,0
DQ rlc_pc_480
DD 4040,30840,1,0
DQ rlc_pc_481
DD 4040,30840,1,0
DQ rlc_pc_482
DD 4040,30840,1,0
DQ rlc_pc_483
DD 4040,30840,1,0
DQ rlc_pc_484
DD 4040,30840,1,0
DQ rlc_pc_485
DD 4040,30840,1,0
DQ rlc_pc_486
DD 4040,30840,1,0
DQ rlc_pc_487
DD 4040,30840,1,0
DQ rlc_pc_488
DD 4040,30840,1,0
DQ rlc_pc_489
DD 4040,30840,1,0
DQ rlc_pc_490
DD 4040,30840,1,0
DQ rlc_pc_491
DD 4040,30840,1,0
DQ rlc_pc_492
DD 4040,30840,1,0
DQ rlc_pc_493
DD 4040,30840,1,0
DQ rlc_pc_494
DD 4040,30840,1,0
DQ rlc_pc_495
DD 4040,30840,1,0
DQ rlc_pc_496
DD 4040,30840,1,0
DQ rlc_pc_497
DD 4040,30840,1,0
DQ rlc_pc_498
DD 4040,30840,1,0
DQ rlc_pc_499
DD 4040,30840,1,0
DQ rlc_pc_500
DD 4040,30840,1,0
DQ rlc_pc_501
DD 4040,30840,1,0
DQ rlc_pc_502
DD 4040,30840,1,0
DQ rlc_pc_503
DD 4040,30840,1,0
DQ rlc_pc_504
DD 4040,30840,1,0
DQ rlc_pc_505
DD 4040,30840,1,0
DQ rlc_pc_506
DD 4040,30840,1,0
DQ rlc_pc_507
DD 4040,30840,1,0
DQ rlc_pc_508
DD 4048,30840,1,0
DQ rlc_pc_509
DD 4040,30840,1,0
DQ rlc_pc_510
DD 0,0,0,0
DQ rlc_pc_511
DD 4040,30840,1,0
DQ rlc_pc_512
DD 4040,30840,1,0
DQ rlc_pc_513
DD 4040,30840,1,0
DQ rlc_pc_514
DD 4040,30840,1,0
DQ rlc_pc_515
DD 4040,30840,1,0
DQ rlc_pc_516
DD 4040,30840,1,0
DQ rlc_pc_517
DD 4040,30840,1,0
DQ rlc_pc_518
DD 4040,30840,1,0
DQ rlc_pc_519
DD 4040,30840,1,0
DQ rlc_pc_520
DD 4040,30840,1,0
DQ rlc_pc_521
DD 4040,30840,1,0
DQ rlc_pc_522
DD 4040,30840,1,0
DQ rlc_pc_523
DD 4040,30840,1,0
DQ rlc_pc_524
DD 4040,30840,1,0
DQ rlc_pc_525
DD 4040,30840,1,0
DQ rlc_pc_526
DD 4040,30840,1,0
DQ rlc_pc_527
DD 4048,30840,1,0
DQ rlc_pc_528
DD 4040,30840,1,0
DQ rlc_pc_529
DD 0,0,0,0
DQ rlc_pc_530
DD 0,0,0,0
DQ rlc_pc_531
DD 8,0,0,0
DQ rlc_pc_532
DD 4040,0,0,0
DQ rlc_pc_533
DD 4040,0,0,0
DQ rlc_pc_534
DD 4040,0,0,0
DQ rlc_pc_535
DD 4040,0,0,0
DQ rlc_pc_536
DD 4040,8,0,0
DQ rlc_pc_537
DD 4040,24,0,0
DQ rlc_pc_538
DD 4040,56,0,0
DQ rlc_pc_539
DD 4040,120,0,0
DQ rlc_pc_540
DD 4040,120,0,0
DQ rlc_pc_541
DD 4040,120,0,0
DQ rlc_pc_542
DD 4040,120,0,0
DQ rlc_pc_543
DD 4040,120,0,0
DQ rlc_pc_544
DD 4040,2168,0,0
DQ rlc_pc_545
DD 4040,6264,0,0
DQ rlc_pc_546
DD 4040,14456,0,0
DQ rlc_pc_547
DD 4040,30840,0,0
DQ rlc_pc_548
DD 4040,30840,1,0
DQ rlc_pc_549
DD 4040,30840,1,0
DQ rlc_pc_550
DD 4040,30840,1,0
DQ rlc_pc_551
DD 4040,30840,1,0
DQ rlc_pc_552
DD 4040,30840,1,0
DQ rlc_pc_553
DD 4040,30840,1,0
DQ rlc_pc_554
DD 4040,30840,1,0
DQ rlc_pc_555
DD 4040,30840,1,0
DQ rlc_pc_556
DD 4040,30840,1,0
DQ rlc_pc_557
DD 4040,30840,1,0
DQ rlc_pc_558
DD 4040,30840,1,0
DQ rlc_pc_559
DD 4040,30840,1,0
DQ rlc_pc_560
DD 4040,30840,1,0
DQ rlc_pc_561
DD 4040,30840,1,0
DQ rlc_pc_562
DD 4040,30840,1,0
DQ rlc_pc_563
DD 4040,30840,1,0
DQ rlc_pc_564
DD 4040,30840,1,0
DQ rlc_pc_565
DD 4040,30840,1,0
DQ rlc_pc_566
DD 4040,30840,1,0
DQ rlc_pc_567
DD 4040,30840,1,0
DQ rlc_pc_568
DD 4040,30840,1,0
DQ rlc_pc_569
DD 4040,30840,1,0
DQ rlc_pc_570
DD 4040,30840,1,0
DQ rlc_pc_571
DD 4040,30840,1,0
DQ rlc_pc_572
DD 4040,30840,1,0
DQ rlc_pc_573
DD 4040,30840,1,0
DQ rlc_pc_574
DD 4040,30840,1,0
DQ rlc_pc_575
DD 4040,30840,1,0
DQ rlc_pc_576
DD 4040,30840,1,0
DQ rlc_pc_577
DD 4040,30840,1,0
DQ rlc_pc_578
DD 4040,30840,1,0
DQ rlc_pc_579
DD 4040,30840,1,0
DQ rlc_pc_580
DD 4040,30840,1,0
DQ rlc_pc_581
DD 4040,30840,1,0
DQ rlc_pc_582
DD 4040,30840,1,0
DQ rlc_pc_583
DD 4040,30840,1,0
DQ rlc_pc_584
DD 4040,30840,1,0
DQ rlc_pc_585
DD 4040,30840,1,0
DQ rlc_pc_586
DD 4040,30840,1,0
DQ rlc_pc_587
DD 4040,30840,1,0
DQ rlc_pc_588
DD 4040,30840,1,0
DQ rlc_pc_589
DD 4040,30840,1,0
DQ rlc_pc_590
DD 4040,30840,1,0
DQ rlc_pc_591
DD 4040,30840,1,0
DQ rlc_pc_592
DD 4040,30840,1,0
DQ rlc_pc_593
DD 4040,30840,1,0
DQ rlc_pc_594
DD 4040,30840,1,0
DQ rlc_pc_595
DD 4040,30840,1,0
DQ rlc_pc_596
DD 4040,30840,1,0
DQ rlc_pc_597
DD 4040,30840,1,0
DQ rlc_pc_598
DD 4040,30840,1,0
DQ rlc_pc_599
DD 4040,30840,1,0
DQ rlc_pc_600
DD 4040,30840,1,0
DQ rlc_pc_601
DD 4040,30840,1,0
DQ rlc_pc_602
DD 4040,30840,1,0
DQ rlc_pc_603
DD 4040,30840,1,0
DQ rlc_pc_604
DD 4040,30840,1,0
DQ rlc_pc_605
DD 4040,30840,1,0
DQ rlc_pc_606
DD 4040,30840,1,0
DQ rlc_pc_607
DD 4040,30840,1,0
DQ rlc_pc_608
DD 4040,30840,1,0
DQ rlc_pc_609
DD 4040,30840,1,0
DQ rlc_pc_610
DD 4040,30840,1,0
DQ rlc_pc_611
DD 4040,30840,1,0
DQ rlc_pc_612
DD 4048,30840,1,0
DQ rlc_pc_613
DD 4040,30840,1,0
DQ rlc_pc_614
DD 4040,30840,1,0
DQ rlc_pc_615
DD 4040,30840,1,0
DQ rlc_pc_616
DD 4040,30840,1,0
DQ rlc_pc_617
DD 4040,30840,1,0
DQ rlc_pc_618
DD 4040,30840,1,0
DQ rlc_pc_619
DD 4040,30840,1,0
DQ rlc_pc_620
DD 4040,30840,1,0
DQ rlc_pc_621
DD 4040,30840,1,0
DQ rlc_pc_622
DD 4040,30840,1,0
DQ rlc_pc_623
DD 4040,30840,1,0
DQ rlc_pc_624
DD 4040,30840,1,0
DQ rlc_pc_625
DD 4040,30840,1,0
DQ rlc_pc_626
DD 4040,30840,1,0
DQ rlc_pc_627
DD 4040,30840,1,0
DQ rlc_pc_628
DD 4040,30840,1,0
DQ rlc_pc_629
DD 4040,30840,1,0
DQ rlc_pc_630
DD 4048,30840,1,0
DQ rlc_pc_631
DD 4040,30840,1,0
DQ rlc_pc_632
DD 4040,30840,1,0
DQ rlc_pc_633
DD 4040,30840,1,0
DQ rlc_pc_634
DD 4040,30840,1,0
DQ rlc_pc_635
DD 4040,30840,1,0
DQ rlc_pc_636
DD 4040,30840,1,0
DQ rlc_pc_637
DD 4040,30840,1,0
DQ rlc_pc_638
DD 4040,30840,1,0
DQ rlc_pc_639
DD 4040,30840,1,0
DQ rlc_pc_640
DD 4040,30840,1,0
DQ rlc_pc_641
DD 4040,30840,1,0
DQ rlc_pc_642
DD 4040,30840,1,0
DQ rlc_pc_643
DD 4040,30840,1,0
DQ rlc_pc_644
DD 4040,30840,1,0
DQ rlc_pc_645
DD 4040,30840,1,0
DQ rlc_pc_646
DD 4040,30840,1,0
DQ rlc_pc_647
DD 4040,30840,1,0
DQ rlc_pc_648
DD 4040,30840,1,0
DQ rlc_pc_649
DD 4040,30840,1,0
DQ rlc_pc_650
DD 4040,30840,1,0
DQ rlc_pc_651
DD 4040,30840,1,0
DQ rlc_pc_652
DD 4040,30840,1,0
DQ rlc_pc_653
DD 4040,30840,1,0
DQ rlc_pc_654
DD 4040,30840,1,0
DQ rlc_pc_655
DD 4040,30840,1,0
DQ rlc_pc_656
DD 4040,30840,1,0
DQ rlc_pc_657
DD 4040,30840,1,0
DQ rlc_pc_658
DD 4040,30840,1,0
DQ rlc_pc_659
DD 4040,30840,1,0
DQ rlc_pc_660
DD 4040,30840,1,0
DQ rlc_pc_661
DD 4040,30840,1,0
DQ rlc_pc_662
DD 4040,30840,1,0
DQ rlc_pc_663
DD 4040,30840,1,0
DQ rlc_pc_664
DD 4040,30840,1,0
DQ rlc_pc_665
DD 4040,30840,1,0
DQ rlc_pc_666
DD 4040,30840,1,0
DQ rlc_pc_667
DD 4040,30840,1,0
DQ rlc_pc_668
DD 4040,30840,1,0
DQ rlc_pc_669
DD 4040,30840,1,0
DQ rlc_pc_670
DD 4040,30840,1,0
DQ rlc_pc_671
DD 4040,30840,1,0
DQ rlc_pc_672
DD 4040,30840,1,0
DQ rlc_pc_673
DD 4040,30840,1,0
DQ rlc_pc_674
DD 4040,30840,1,0
DQ rlc_pc_675
DD 4040,30840,1,0
DQ rlc_pc_676
DD 4040,30840,1,0
DQ rlc_pc_677
DD 4040,30840,1,0
DQ rlc_pc_678
DD 4040,30840,1,0
DQ rlc_pc_679
DD 4040,30840,1,0
DQ rlc_pc_680
DD 4040,30840,1,0
DQ rlc_pc_681
DD 4040,30840,1,0
DQ rlc_pc_682
DD 4040,30840,1,0
DQ rlc_pc_683
DD 4040,30840,1,0
DQ rlc_pc_684
DD 4048,30840,1,0
DQ rlc_pc_685
DD 4040,30840,1,0
DQ rlc_pc_686
DD 0,0,0,0
DQ rlc_pc_687
DD 4040,30840,1,0
DQ rlc_pc_688
DD 4040,30840,1,0
DQ rlc_pc_689
DD 4040,30840,1,0
DQ rlc_pc_690
DD 4040,30840,1,0
DQ rlc_pc_691
DD 4040,30840,1,0
DQ rlc_pc_692
DD 4040,30840,1,0
DQ rlc_pc_693
DD 4040,30840,1,0
DQ rlc_pc_694
DD 4040,30840,1,0
DQ rlc_pc_695
DD 4040,30840,1,0
DQ rlc_pc_696
DD 4040,30840,1,0
DQ rlc_pc_697
DD 4040,30840,1,0
DQ rlc_pc_698
DD 4040,30840,1,0
DQ rlc_pc_699
DD 4040,30840,1,0
DQ rlc_pc_700
DD 4040,30840,1,0
DQ rlc_pc_701
DD 4040,30840,1,0
DQ rlc_pc_702
DD 4040,30840,1,0
DQ rlc_pc_703
DD 4048,30840,1,0
DQ rlc_pc_704
DD 4040,30840,1,0
DQ rlc_pc_705
DD 0,0,0,0
END
