# Generated from java-escape by ANTLR 4.5
from antlr4 import *

# This class defines a complete generic visitor for a parse tree produced by MiniCParser.

class MiniCVisitor(ParseTreeVisitor):

    # Visit a parse tree produced by MiniCParser#program.
    def visitProgram(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#decl.
    def visitDecl(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#var_decl.
    def visitVar_decl(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#type_spec.
    def visitType_spec(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#fun_decl.
    def visitFun_decl(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#params.
    def visitParams(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#param.
    def visitParam(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#stmt.
    def visitStmt(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#expr_stmt.
    def visitExpr_stmt(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#while_stmt.
    def visitWhile_stmt(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#compound_stmt.
    def visitCompound_stmt(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#local_decl.
    def visitLocal_decl(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#if_stmt.
    def visitIf_stmt(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#return_stmt.
    def visitReturn_stmt(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#expr.
    def visitExpr(self, ctx):
        return self.visitChildren(ctx)


    # Visit a parse tree produced by MiniCParser#args.
    def visitArgs(self, ctx):
        return self.visitChildren(ctx)


